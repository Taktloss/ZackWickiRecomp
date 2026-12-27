#include "present_filter.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <string>

#include "webgpu/gpu.hpp"

#include "../third_party/smaa/AreaTex.h"
#include "../third_party/smaa/SearchTex.h"

// WGSL ports of SMAA 1x (Jimenez et al., MIT, see third_party/smaa) and of AMD FidelityFX FSR 1
// (EASU and RCAS, MIT).
namespace present_filter {
namespace {

using aurora::webgpu::g_device;
using aurora::webgpu::g_queue;
using aurora::webgpu::TextureWithSampler;
using aurora::webgpu::Viewport;

std::atomic<bool> s_smaa{false};
std::atomic<bool> s_fsr1{false};
std::atomic<float> s_sharpness{0.0f};

struct Uniforms {
    float sourceSize[2];
    float targetSize[2];
    float sharpness;
    float pad[3];
};

constexpr const char* kCommon = R"(
struct Uniforms { source: vec2f, target_size: vec2f, sharpness: f32 };
@group(0) @binding(0) var<uniform> u: Uniforms;
@group(0) @binding(1) var lin: sampler;
@group(0) @binding(2) var t0: texture_2d<f32>;
@group(0) @binding(3) var t1: texture_2d<f32>;
@group(0) @binding(4) var t2: texture_2d<f32>;

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
    return vec4f(f32(i32(i & 1u) * 4 - 1), f32(i32(i & 2u) * 2 - 1), 0.0, 1.0);
}
fn at(p: vec2i) -> vec3f {
    return textureLoad(t0, clamp(p, vec2i(0), vec2i(textureDimensions(t0)) - 1), 0).rgb;
}
fn luma(c: vec3f) -> f32 { return dot(c, vec3f(0.2126, 0.7152, 0.0722)); }
)";

constexpr const char* kSmaaEdges = R"(
@fragment
fn fs_main(@builtin(position) pos: vec4f) -> @location(0) vec4f {
    let p = vec2i(pos.xy);
    let l = luma(at(p));
    let left = luma(at(p + vec2i(-1, 0)));
    let top = luma(at(p + vec2i(0, -1)));
    let d = abs(l - vec2f(left, top));
    var edges = step(vec2f(0.1), d);
    if (edges.x + edges.y == 0.0) { return vec4f(0.0); }
    let rb = abs(l - vec2f(luma(at(p + vec2i(1, 0))), luma(at(p + vec2i(0, 1)))));
    let far = abs(vec2f(left, top) - vec2f(luma(at(p + vec2i(-2, 0))), luma(at(p + vec2i(0, -2)))));
    let most = max(max(d, rb), far);
    edges *= step(vec2f(max(most.x, most.y)), 2.0 * d);
    return vec4f(edges, 0.0, 0.0);
}
)";

// t0: edges, t1: area texture, t2: search texture
constexpr const char* kSmaaWeights = R"(
const STEPS = 16.0;
const DIAG = 8.0;
const AREA = 1.0 / vec2f(160.0, 560.0);
fn edge(uv: vec2f) -> vec2f { return textureSampleLevel(t0, lin, uv, 0.0).rg; }
fn edge_at(uv: vec2f, o: vec2f) -> vec2f { return edge(uv + o / u.source); }
fn decode(e: vec2f) -> vec2f { return round(vec2f(e.x * abs(5.0 * e.x - 3.75), e.y)); }

struct Diag { d: vec2f, e: vec2f };
fn diag1(uv: vec2f, dir: vec2f) -> Diag {
    var r = Diag(vec2f(-1.0, 1.0), vec2f(0.0));
    var p = uv;
    while (r.d.x < DIAG - 1.0 && r.d.y > 0.9) {
        p += dir / u.source;
        r.d.x += 1.0;
        r.e = edge(p);
        r.d.y = dot(r.e, vec2f(0.5));
    }
    return r;
}
fn diag2(uv: vec2f, dir: vec2f) -> Diag {
    var r = Diag(vec2f(-1.0, 1.0), vec2f(0.0));
    var p = uv + vec2f(0.25 / u.source.x, 0.0);
    while (r.d.x < DIAG - 1.0 && r.d.y > 0.9) {
        p += dir / u.source;
        r.d.x += 1.0;
        r.e = decode(edge(p));
        r.d.y = dot(r.e, vec2f(0.5));
    }
    return r;
}
fn area_diag(dist: vec2f, e: vec2f) -> vec2f {
    let uv = AREA * (20.0 * e + dist) + 0.5 * AREA + vec2f(0.5, 0.0);
    return textureSampleLevel(t1, lin, uv, 0.0).rg;
}
fn diagonal(uv: vec2f, e: vec2f) -> vec2f {
    var w = vec2f(0.0);
    var a = vec2f(0.0);
    if (e.x > 0.0) {
        let r = diag1(uv, vec2f(-1.0, 1.0));
        a = r.d + vec2f(select(0.0, 1.0, r.e.y > 0.9), 0.0);
    }
    var b = diag1(uv, vec2f(1.0, -1.0)).d;
    if (a.x + b.x > 2.0) {
        let c1 = decode(edge_at(uv, vec2f(-a.x + 0.25 - 1.0, a.x)));
        let c2 = decode(edge_at(uv, vec2f(b.x + 1.0, -b.x - 0.25)));
        var cc = 2.0 * vec2f(c1.y, c2.y) + vec2f(c1.x, c2.x);
        cc = select(cc, vec2f(0.0), vec2f(a.y, b.y) >= vec2f(0.9));
        w += area_diag(vec2f(a.x, b.x), cc);
    }
    a = diag2(uv, vec2f(-1.0, -1.0)).d;
    b = vec2f(0.0);
    if (edge_at(uv, vec2f(1.0, 0.0)).x > 0.0) {
        let r = diag2(uv, vec2f(1.0, 1.0));
        b = r.d + vec2f(select(0.0, 1.0, r.e.y > 0.9), 0.0);
    }
    if (a.x + b.x > 2.0) {
        let c1 = edge_at(uv, vec2f(-a.x - 1.0, -a.x)).y;
        let c2 = edge_at(uv, vec2f(-a.x, -a.x - 1.0)).x;
        let c3 = edge_at(uv, vec2f(b.x + 1.0, b.x));
        var cc = 2.0 * vec2f(c1, c3.y) + vec2f(c2, c3.x);
        cc = select(cc, vec2f(0.0), vec2f(a.y, b.y) >= vec2f(0.9));
        w += area_diag(vec2f(a.x, b.x), cc).yx;
    }
    return w;
}

fn search_length(e: vec2f, offset: f32) -> f32 {
    let scale = (vec2f(66.0, 33.0) * vec2f(0.5, -1.0) + vec2f(-1.0, 1.0)) / vec2f(64.0, 16.0);
    let bias = (vec2f(66.0, 33.0) * vec2f(offset, 1.0) + vec2f(0.5, -0.5)) / vec2f(64.0, 16.0);
    return 3.25 - (255.0 / 127.0) * textureSampleLevel(t2, lin, scale * e + bias, 0.0).r;
}
// sign -1: left, +1: right
fn search_x(start: vec2f, end: f32, sign: f32) -> f32 {
    var uv = start;
    var e = vec2f(0.0, 1.0);
    while ((end - uv.x) * sign > 0.0 && e.y > 0.8281 && e.x == 0.0) {
        e = edge(uv);
        uv.x += sign * 2.0 / u.source.x;
    }
    return uv.x - sign * search_length(e, select(0.0, 0.5, sign > 0.0)) / u.source.x;
}
fn search_y(start: vec2f, end: f32, sign: f32) -> f32 {
    var uv = start;
    var e = vec2f(1.0, 0.0);
    while ((end - uv.y) * sign > 0.0 && e.x > 0.8281 && e.y == 0.0) {
        e = edge(uv);
        uv.y += sign * 2.0 / u.source.y;
    }
    return uv.y - sign * search_length(e.yx, select(0.0, 0.5, sign > 0.0)) / u.source.y;
}
fn area(dist: vec2f, e1: f32, e2: f32) -> vec2f {
    return textureSampleLevel(t1, lin, AREA * (16.0 * round(4.0 * vec2f(e1, e2)) + dist) + 0.5 * AREA, 0.0).rg;
}
fn rounding(d: vec2f) -> vec2f {
    let near = step(d, d.yx);
    return 0.75 * near / (near.x + near.y);
}

@fragment
fn fs_main(@builtin(position) pos: vec4f) -> @location(0) vec4f {
    let px = 1.0 / u.source;
    let uv = pos.xy * px;
    var w = vec4f(0.0);
    var e = textureLoad(t0, vec2i(pos.xy), 0).rg;
    if (e.y > 0.0) {
        let g = diagonal(uv, e);
        w = vec4f(g, 0.0, 0.0);
        if (g.x == -g.y) {
            let y = uv.y - 0.25 * px.y;
            let start = uv + vec2f(-0.25, -0.125) * px;
            let start2 = uv + vec2f(1.25, -0.125) * px;
            let x1 = search_x(start, start.x - 2.0 * STEPS * px.x, -1.0);
            let x2 = search_x(start2, start2.x + 2.0 * STEPS * px.x, 1.0);
            let d = abs(round(u.source.x * vec2f(x1, x2) - pos.xx));
            let e1 = edge(vec2f(x1, y)).x;
            let e2 = edge(vec2f(x2 + px.x, y)).x;
            var s = area(sqrt(d), e1, e2);
            let r = rounding(d);
            let l = vec2f(x1, uv.y);
            let h = vec2f(x2, uv.y);
            var f = vec2f(1.0);
            f.x -= r.x * edge_at(l, vec2f(0.0, 1.0)).x + r.y * edge_at(h, vec2f(1.0, 1.0)).x;
            f.y -= r.x * edge_at(l, vec2f(0.0, -2.0)).x + r.y * edge_at(h, vec2f(1.0, -2.0)).x;
            s *= saturate(f);
            w = vec4f(s, 0.0, 0.0);
        } else {
            e.x = 0.0;
        }
    }
    if (e.x > 0.0) {
        let x = uv.x - 0.25 * px.x;
        let start = uv + vec2f(-0.125, -0.25) * px;
        let start2 = uv + vec2f(-0.125, 1.25) * px;
        let y1 = search_y(start, start.y - 2.0 * STEPS * px.y, -1.0);
        let y2 = search_y(start2, start2.y + 2.0 * STEPS * px.y, 1.0);
        let d = abs(round(u.source.y * vec2f(y1, y2) - pos.yy));
        let e1 = edge(vec2f(x, y1)).y;
        let e2 = edge(vec2f(x, y2 + px.y)).y;
        var s = area(sqrt(d), e1, e2);
        let r = rounding(d);
        let l = vec2f(uv.x, y1);
        let h = vec2f(uv.x, y2);
        var f = vec2f(1.0);
        f.x -= r.x * edge_at(l, vec2f(1.0, 0.0)).y + r.y * edge_at(h, vec2f(1.0, 1.0)).y;
        f.y -= r.x * edge_at(l, vec2f(-2.0, 0.0)).y + r.y * edge_at(h, vec2f(-2.0, 1.0)).y;
        s *= saturate(f);
        w = vec4f(w.xy, s);
    }
    return w;
}
)";

// t0: picture, t1: blend weights
constexpr const char* kSmaaBlend = R"(
fn weight(p: vec2i) -> vec4f { return textureLoad(t1, min(p, vec2i(textureDimensions(t1)) - 1), 0); }
@fragment
fn fs_main(@builtin(position) pos: vec4f) -> @location(0) vec4f {
    let p = vec2i(pos.xy);
    let own = weight(p);
    let a = vec4f(weight(p + vec2i(1, 0)).w, weight(p + vec2i(0, 1)).y, own.z, own.x);
    if (dot(a, vec4f(1.0)) < 1e-5) { return vec4f(at(p), 1.0); }
    let horizontal = max(a.x, a.z) > max(a.y, a.w);
    let offset = select(vec4f(0.0, a.y, 0.0, a.w), vec4f(a.x, 0.0, a.z, 0.0), horizontal);
    var w = select(a.yw, a.xz, horizontal);
    w /= w.x + w.y;
    let c = w.x * textureSampleLevel(t0, lin, (pos.xy + offset.xy) / u.source, 0.0).rgb +
            w.y * textureSampleLevel(t0, lin, (pos.xy - offset.zw) / u.source, 0.0).rgb;
    return vec4f(c, 1.0);
}
)";

constexpr const char* kEasu = R"(
fn gray(c: vec3f) -> f32 { return c.b * 0.5 + c.r * 0.5 + c.g; }
// Gradient direction (xy) and edge strength (z) of one of the four inner pixels.
fn analyse(sum: ptr<function, vec3f>, w: f32, a: f32, b: f32, c: f32, d: f32, e: f32) {
    let x = d - b;
    let y = e - a;
    let lx = saturate(abs(x) / max(max(abs(d - c), abs(c - b)), 1e-5));
    let ly = saturate(abs(y) / max(max(abs(e - c), abs(c - a)), 1e-5));
    *sum += w * vec3f(x, y, lx * lx + ly * ly);
}
@fragment
fn fs_main(@builtin(position) pos: vec4f) -> @location(0) vec4f {
    let at_source = pos.xy * u.source / u.target_size - 0.5;
    let base = floor(at_source);
    let p = at_source - base;
    let o = vec2i(base);
    let tap = array<vec2i, 12>(vec2i(0, -1), vec2i(1, -1), vec2i(-1, 0), vec2i(0, 0), vec2i(1, 0), vec2i(2, 0),
                               vec2i(-1, 1), vec2i(0, 1), vec2i(1, 1), vec2i(2, 1), vec2i(0, 2), vec2i(1, 2));
    var c: array<vec3f, 12>;
    var l: array<f32, 12>;
    for (var i = 0; i < 12; i++) {
        c[i] = at(o + tap[i]);
        l[i] = gray(c[i]);
    }
    // 0 b, 1 c, 2 e, 3 f, 4 g, 5 h, 6 i, 7 j, 8 k, 9 l, 10 n, 11 o
    var sum = vec3f(0.0);
    analyse(&sum, (1.0 - p.x) * (1.0 - p.y), l[0], l[2], l[3], l[4], l[7]);
    analyse(&sum, p.x * (1.0 - p.y), l[1], l[3], l[4], l[5], l[8]);
    analyse(&sum, (1.0 - p.x) * p.y, l[3], l[6], l[7], l[8], l[10]);
    analyse(&sum, p.x * p.y, l[4], l[7], l[8], l[9], l[11]);
    let square = dot(sum.xy, sum.xy);
    let dir = select(sum.xy * inverseSqrt(max(square, 1e-9)), vec2f(1.0, 0.0), square < 1.0 / 32768.0);
    let len = 0.25 * sum.z * sum.z;
    let stretch = 1.0 / max(abs(dir.x), abs(dir.y));
    let scale = vec2f(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
    let lobe = 0.5 + (0.21 - 0.5) * len;
    let limit = 1.0 / lobe;
    var color = vec3f(0.0);
    var total = 0.0;
    for (var i = 0; i < 12; i++) {
        let off = vec2f(tap[i]) - p;
        let v = vec2f(dot(off, dir), dot(off, vec2f(-dir.y, dir.x))) * scale;
        let d2 = min(dot(v, v), limit);
        let b = 0.4 * d2 - 1.0;
        let a = lobe * d2 - 1.0;
        let w = (1.5625 * b * b - 0.5625) * a * a;
        color += c[i] * w;
        total += w;
    }
    let lo = min(min(c[3], c[4]), min(c[7], c[8]));
    let hi = max(max(c[3], c[4]), max(c[7], c[8]));
    return vec4f(clamp(color / total, lo, hi), 1.0);
}
)";

constexpr const char* kRcas = R"(
@fragment
fn fs_main(@builtin(position) pos: vec4f) -> @location(0) vec4f {
    let p = vec2i(pos.xy);
    let b = at(p + vec2i(0, -1));
    let d = at(p + vec2i(-1, 0));
    let e = at(p);
    let f = at(p + vec2i(1, 0));
    let h = at(p + vec2i(0, 1));
    let lo = min(min(b, d), min(f, h));
    let hi = max(max(b, d), max(f, h));
    // Pure black and pure white neighbourhoods are common here: keep both divisions finite.
    let hit_min = min(lo, e) / max(4.0 * hi, vec3f(1e-4));
    let hit_max = (1.0 - max(hi, e)) / min(4.0 * lo - 4.0, vec3f(-1e-4));
    let lobes = max(-hit_min, hit_max);
    let lobe = clamp(max(lobes.r, max(lobes.g, lobes.b)), -0.1875, 0.0) * u.sharpness;
    return vec4f((lobe * (b + d + f + h) + e) / (4.0 * lobe + 1.0), 1.0);
}
)";

struct Pass {
    const char* label;
    const char* code;
    wgpu::TextureFormat format;
    wgpu::RenderPipeline pipeline;
    TextureWithSampler target;
};

struct State {
    wgpu::BindGroupLayout layout;
    wgpu::PipelineLayout pipelineLayout;
    wgpu::Buffer uniforms;
    wgpu::Sampler sampler;
    wgpu::TextureView empty, area, search;
    Pass edges{"SMAA edges", kSmaaEdges}, weights{"SMAA weights", kSmaaWeights},
        blend{"SMAA blend", kSmaaBlend}, easu{"FSR 1 EASU", kEasu}, rcas{"FSR 1 RCAS", kRcas};
};
// Render worker only.
State s_state;

wgpu::TextureView Upload(wgpu::TextureFormat format, uint32_t width, uint32_t height, uint32_t pixel, const uint8_t* data) {
    const wgpu::Extent3D size{width, height, 1};
    const wgpu::TextureDescriptor descriptor{
        .label = "Present filter table",
        .usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst,
        .size = size,
        .format = format,
    };
    const auto texture = g_device.CreateTexture(&descriptor);
    const wgpu::TexelCopyTextureInfo target{.texture = texture};
    const wgpu::TexelCopyBufferLayout layout{.bytesPerRow = width * pixel, .rowsPerImage = height};
    g_queue.WriteTexture(&target, data, static_cast<size_t>(width) * height * pixel, &layout, &size);
    return texture.CreateView();
}

void Prepare() {
    if (s_state.layout) return;
    std::array<wgpu::BindGroupLayoutEntry, 5> entries{};
    for (uint32_t i = 0; i < entries.size(); ++i) {
        entries[i].binding = i;
        entries[i].visibility = wgpu::ShaderStage::Fragment;
        if (i >= 2) entries[i].texture = {.sampleType = wgpu::TextureSampleType::Float, .viewDimension = wgpu::TextureViewDimension::e2D};
    }
    entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
    entries[1].sampler.type = wgpu::SamplerBindingType::Filtering;
    const wgpu::BindGroupLayoutDescriptor layout{.entryCount = entries.size(), .entries = entries.data()};
    s_state.layout = g_device.CreateBindGroupLayout(&layout);
    const wgpu::PipelineLayoutDescriptor pipelineLayout{.bindGroupLayoutCount = 1, .bindGroupLayouts = &s_state.layout};
    s_state.pipelineLayout = g_device.CreatePipelineLayout(&pipelineLayout);
    const wgpu::BufferDescriptor buffer{
        .label = "Present filter uniforms",
        .usage = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::Uniform,
        .size = sizeof(Uniforms),
    };
    s_state.uniforms = g_device.CreateBuffer(&buffer);
    const wgpu::SamplerDescriptor sampler{
        .label = "Present filter sampler",
        .magFilter = wgpu::FilterMode::Linear,
        .minFilter = wgpu::FilterMode::Linear,
    };
    s_state.sampler = g_device.CreateSampler(&sampler);
    constexpr uint8_t kBlack[4] = {};
    s_state.empty = Upload(wgpu::TextureFormat::RGBA8Unorm, 1, 1, 4, kBlack);
    s_state.area = Upload(wgpu::TextureFormat::RG8Unorm, AREATEX_WIDTH, AREATEX_HEIGHT, 2, areaTexBytes);
    s_state.search = Upload(wgpu::TextureFormat::R8Unorm, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, 1, searchTexBytes);
    const auto surface = aurora::webgpu::g_graphicsConfig.surfaceConfiguration.format;
    for (Pass* pass : {&s_state.blend, &s_state.easu, &s_state.rcas}) pass->format = surface;
    s_state.edges.format = wgpu::TextureFormat::RG8Unorm;
    s_state.weights.format = wgpu::TextureFormat::RGBA8Unorm;
}

void PreparePass(Pass& pass, uint32_t width, uint32_t height) {
    if (!pass.pipeline) {
        const std::string code = std::string(kCommon) + pass.code;
        wgpu::ShaderSourceWGSL source{};
        source.code = std::string_view(code);
        const wgpu::ShaderModuleDescriptor moduleDescriptor{.nextInChain = &source, .label = pass.label};
        const auto module = g_device.CreateShaderModule(&moduleDescriptor);
        const wgpu::ColorTargetState color{.format = pass.format, .writeMask = wgpu::ColorWriteMask::All};
        const wgpu::FragmentState fragment{.module = module, .entryPoint = "fs_main", .targetCount = 1, .targets = &color};
        const wgpu::RenderPipelineDescriptor descriptor{
            .label = pass.label,
            .layout = s_state.pipelineLayout,
            .vertex = {.module = module, .entryPoint = "vs_main"},
            .primitive = {.topology = wgpu::PrimitiveTopology::TriangleList},
            .fragment = &fragment,
        };
        pass.pipeline = g_device.CreateRenderPipeline(&descriptor);
    }
    if (!pass.target.view || pass.target.size.width != width || pass.target.size.height != height) {
        const wgpu::Extent3D size{width, height, 1};
        const wgpu::TextureDescriptor descriptor{
            .label = pass.label,
            .usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding,
            .size = size,
            .format = pass.format,
        };
        const auto texture = g_device.CreateTexture(&descriptor);
        pass.target = {.texture = texture, .view = texture.CreateView(), .size = size, .format = pass.format, .sampler = s_state.sampler};
    }
}

const TextureWithSampler& Run(const wgpu::CommandEncoder& encoder, Pass& pass, uint32_t width, uint32_t height,
                              const wgpu::TextureView& first, const wgpu::TextureView& second = {},
                              const wgpu::TextureView& third = {}) {
    PreparePass(pass, width, height);
    const std::array entries{
        wgpu::BindGroupEntry{.binding = 0, .buffer = s_state.uniforms, .size = sizeof(Uniforms)},
        wgpu::BindGroupEntry{.binding = 1, .sampler = s_state.sampler},
        wgpu::BindGroupEntry{.binding = 2, .textureView = first},
        wgpu::BindGroupEntry{.binding = 3, .textureView = second ? second : s_state.empty},
        wgpu::BindGroupEntry{.binding = 4, .textureView = third ? third : s_state.empty},
    };
    const wgpu::BindGroupDescriptor group{.layout = s_state.layout, .entryCount = entries.size(), .entries = entries.data()};
    const wgpu::RenderPassColorAttachment attachment{
        .view = pass.target.view,
        .loadOp = wgpu::LoadOp::Clear,
        .storeOp = wgpu::StoreOp::Store,
    };
    const wgpu::RenderPassDescriptor descriptor{.label = pass.label, .colorAttachmentCount = 1, .colorAttachments = &attachment};
    const auto encoded = encoder.BeginRenderPass(&descriptor);
    encoded.SetPipeline(pass.pipeline);
    encoded.SetBindGroup(0, g_device.CreateBindGroup(&group));
    encoded.Draw(3);
    encoded.End();
    return pass.target;
}

const TextureWithSampler& Filter(const wgpu::CommandEncoder& encoder, const Viewport& viewport, const TextureWithSampler& source) {
    const float sharpness = s_sharpness.load(std::memory_order_relaxed);
    const uint32_t width = source.size.width, height = source.size.height;
    const uint32_t outWidth = std::max(1u, static_cast<uint32_t>(std::lround(viewport.width)));
    const uint32_t outHeight = std::max(1u, static_cast<uint32_t>(std::lround(viewport.height)));
    Prepare();
    const Uniforms uniforms{{static_cast<float>(width), static_cast<float>(height)},
                            {static_cast<float>(outWidth), static_cast<float>(outHeight)}, sharpness, {}};
    g_queue.WriteBuffer(s_state.uniforms, 0, &uniforms, sizeof(uniforms));

    const TextureWithSampler* picture = &source;
    if (s_smaa.load(std::memory_order_relaxed)) {
        const auto& edges = Run(encoder, s_state.edges, width, height, picture->view);
        const auto& weights = Run(encoder, s_state.weights, width, height, edges.view, s_state.area, s_state.search);
        picture = &Run(encoder, s_state.blend, width, height, picture->view, weights.view);
    }
    const bool shrinking = width > outWidth || height > outHeight;
    if (s_fsr1.load(std::memory_order_relaxed) && !shrinking && (width < outWidth || height < outHeight)) {
        picture = &Run(encoder, s_state.easu, outWidth, outHeight, picture->view);
    } else {
        aurora::webgpu::set_resampler(shrinking ? SAMPLER_AREA : SAMPLER_BILINEAR);
        picture = &aurora::webgpu::resample_present_source(encoder, viewport, *picture);
    }
    if (sharpness > 0.0f) picture = &Run(encoder, s_state.rcas, outWidth, outHeight, picture->view);
    return *picture;
}

} // namespace

void Set(const Settings& settings) noexcept {
    s_smaa.store(settings.smaa, std::memory_order_relaxed);
    s_fsr1.store(settings.fsr1, std::memory_order_relaxed);
    s_sharpness.store(std::clamp(settings.sharpness, 0.0f, 1.0f), std::memory_order_relaxed);
    aurora::webgpu::g_presentFilterShutdown = [] { s_state = {}; };
    aurora::webgpu::g_presentFilter.store(&Filter, std::memory_order_release);
}

} // namespace present_filter
