#include "remote_speaker.h"
#include "virtual_bindings.h"
#include "settings_overlay.h"
#include "virtual_input.h"
#include "virtual_mouse.h"
#include "settings_scale.h"
#include "present_filter.h"
#include "setup_menu.h"
#include "gx_worker.h"
#include "audio_backend.h"
#include "aurora_events.h"
#include "control_hint.h"
#include "controller_button_names.h"
#include "controller_mapping_wizard.h"
#include "debug_rooms.h"
#include "guest_abi/guest_region.h"
#include "input_bindings.h"
#include "late_pointer.h"
#include "mod_folders.h"
#include "motion_trick.h"
#include "game_graphics_options.h"
#include "hle_stubs.h"
#include "music_attenuation.h"
#include "perf_stats.h"
#include "pacing_warning.h"
#include "runtime_config.h"
#include "runtime_log.h"
#include "wiimote_host.h"

#include <imgui.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_timer.h>

#include <array>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <shellapi.h>
#endif

#include <dolphin/pad.h>

extern "C" void PAD_HLE_SetRumbleEnabled(bool enabled);
#include <dolphin/vi.h>
#include <aurora/aurora.h>
#include <aurora/gfx.h>

extern "C" int g_gxFrameCount;

// Defined in runtime/src/hle/audio/ax_mix.cpp. That header is private to the HLE
// directory and is not on this target's include path.
namespace AxDspHle {
void SetMixWorkerEnabled(bool enabled);
}

extern "C" uint32_t SCGetLanguage_HLE(); // sc.cpp

namespace settings_overlay {
namespace {
using setup_menu::L;

const char* GraphicsApiDisplayName() {
    switch (aurora_get_backend()) {
    case BACKEND_D3D11: return "Direct3D 11";
    case BACKEND_D3D12: return "Direct3D 12";
    case BACKEND_METAL: return "Metal";
    case BACKEND_VULKAN: return "Vulkan";
    case BACKEND_OPENGL: return "OpenGL";
    case BACKEND_OPENGLES: return "OpenGL ES";
    case BACKEND_WEBGPU: return "WebGPU";
    case BACKEND_NULL: return "Null";
    case BACKEND_AUTO: return "Automatic";
    }
    return "Unknown";
}

bool g_topBarVisible = false;
int g_setupPage = setup_menu::kHome;
bool g_setupOpened = false;
bool g_popupOpen = false;
std::atomic_bool g_startMenu = false; // the menu is up before the game has started
bool g_ownHints = RuntimeConfigFile::RemoteSetting("hints") != "original"; // instead of the Wii Remote in the game
bool g_hintsShown = false;
bool g_startMenuWanted = RuntimeConfigFile::Get().startMenu.value_or(true);
bool g_exitPromptOpen = false;
bool g_restartPromptOpen = false;
bool g_rumbleEnabled = RuntimeConfigFile::RumbleEnabled(true);
int g_controllerPort = 0;
float g_resolutionScale = RuntimeConfigFile::ResolutionMultiplier(1.0f);
int g_audioVolumePercent = static_cast<int>(std::lround(RuntimeConfigFile::AudioVolume(1.0f) * 100.0f));
int g_musicVolumePercent = static_cast<int>(std::lround(RuntimeConfigFile::MusicVolume(1.0f) * 100.0f));
int g_soundEffectsVolumePercent =
    static_cast<int>(std::lround(RuntimeConfigFile::SoundEffectsVolume(1.0f) * 100.0f));
int g_uiVolumePercent = static_cast<int>(std::lround(RuntimeConfigFile::UiVolume(1.0f) * 100.0f));
int g_remoteVolumePercent = static_cast<int>(std::lround(RuntimeConfigFile::RemoteVolume() * 100.0f));
int g_voicesVolumePercent = static_cast<int>(std::lround(RuntimeConfigFile::VoicesVolume(1.0f) * 100.0f));
bool g_audioMuted = RuntimeConfigFile::AudioMuted(false);
int32_t g_muteHotkey = RuntimeConfigFile::MuteHotkey(SDL_SCANCODE_BACKSLASH);
bool g_audioMixWorker = RuntimeConfigFile::AudioMixWorkerEnabled(true);
bool g_attenuateMusicWhenMediaPlays = RuntimeConfigFile::AttenuateMusicWhenMediaPlays(false);
// 0 like the screen, 1 off, then the listed rates (kPictureFps).
int g_pictureFpsChoice = 0;
int g_displayMode = [] {
    const std::string mode = RuntimeConfigFile::DisplayMode("windowed");
    if (mode == "borderless") {
        return static_cast<int>(AURORA_DISPLAY_MODE_BORDERLESS);
    }
    if (mode == "exclusive") {
        return static_cast<int>(AURORA_DISPLAY_MODE_EXCLUSIVE);
    }
    return static_cast<int>(AURORA_DISPLAY_MODE_WINDOWED);
}();
int g_activeDisplayMode = AURORA_DISPLAY_MODE_WINDOWED; // the menu before the game stays in a window
bool g_skipUnreadyPipelines = RuntimeConfigFile::SkipUnreadyPipelines();
bool g_smaa = RuntimeConfigFile::Get().smaa.value_or(false);
bool g_fsr1 = RuntimeConfigFile::Get().fsr1.value_or(false);
float g_sharpness = RuntimeConfigFile::Get().sharpness.value_or(0.0f);
bool g_vsync = RuntimeConfigFile::Vsync();
bool g_disableCopyFilter = RuntimeConfigFile::DisableCopyFilter(true);
bool g_showFps = RuntimeConfigFile::ShowFps(true);
// The debug overlay is a hidden option: only `[video] debug_options = true` shows it, and without
// that it stays off even if debug_overlay was saved as true earlier.
const bool g_debugOptions = RuntimeConfigFile::DebugOptions(false);
bool g_debugOverlay = g_debugOptions && RuntimeConfigFile::DebugOverlay(false);
bool g_lateTickStart = RuntimeConfigFile::LateTickStart(false);
bool g_vblankPacedPresents = RuntimeConfigFile::VblankPacedPresents(false);
bool g_forceAspect = RuntimeConfigFile::ForceAspectEnabled();
bool g_widescreen = RuntimeConfigFile::WidescreenEnabled(true);
#if defined(__APPLE__)
bool g_metalFxSpatialUpscaling = RuntimeConfigFile::MetalFxSpatialUpscaling(false);
#endif
uint32_t g_disabledPostProcessingPaths = RuntimeConfigFile::DisabledPostProcessingPaths(0);
std::array<int32_t, PAD_MAX_CONTROLLERS> g_configuredControllerIndices = [] {
    std::array<int32_t, PAD_MAX_CONTROLLERS> indices{};
    indices.fill(std::numeric_limits<int32_t>::min());
    return indices;
}();

using ControllerNames::kNativeButtons;
using ControllerNames::NativeButtonItem;
constexpr const auto& kControllerButtons = ControllerNames::kGameCubeButtons;
// Per-port bindings persist as [controller] "<key>_<port + 1>"; keep the config side's port
// count honest against the pad layer's channel count.
static_assert(RuntimeConfigFile::kControllerPortCount == PAD_MAX_CONTROLLERS);

// Classic Controller Pro layout, indexed like kControllerButtons: the SNES-style
// diamond (A right, B bottom, X top, Y left) with digital bumpers driving the GC
// triggers and Z on Back/Select (the same home the NSO GC default gives it).
constexpr std::array<const char*, PAD_BUTTON_COUNT> kClassicProPreset = {
    "east",           // A
    "south",          // B
    "north",          // X
    "west",           // Y
    "start",          // Start
    "back",           // Z
    "left_shoulder",  // L
    "right_shoulder", // R
    "dpad_up", "dpad_down", "dpad_left", "dpad_right",
};

// PlayStation layout: bumpers drive the GC triggers, Z moves to Create/Share.
constexpr std::array<const char*, PAD_BUTTON_COUNT> kPlayStationPreset = {
    "south", "east", "west", "north", "start", "back",
    "left_shoulder", "right_shoulder",
    "dpad_up", "dpad_down", "dpad_left", "dpad_right",
};

struct ResolutionItem {
    const char* label;
    const char* german;
    float scale;
};

using Clock = std::chrono::steady_clock;

constexpr auto kCursorAutoHideDelay = std::chrono::seconds(5);
Clock::time_point g_lastMouseActivity{Clock::now()};
bool g_cursorHidden = false;

constexpr std::array<std::string_view, 3> kDisplayModeConfigNames = {
    "windowed", "borderless", "exclusive",
};

uint64_t g_presentedFrame = 0;
std::atomic_bool g_strapInputAccepted = false;
std::atomic_uint64_t g_startupDismissFrame = UINT64_MAX;
constexpr uint64_t kStrapTransitionCoverFrames = 60;
std::atomic_bool g_bootShadersReady = false;
bool g_bootShaderNotice = false;
uint32_t g_bootShaderTotal = 0; // the most that waited at once, for the progress bar
Clock::time_point g_bootShaderWaitStart{};
constexpr uint32_t kBootShaderNoticeThreshold = 100;
constexpr auto kBootShaderWaitLimit = std::chrono::minutes(3);

constexpr std::array<ResolutionItem, 8> kResolutions = {{
    {"Automatic", "Automatisch", 0.0f}, {"1x (Wii)", "1x (Wii)", 1.0f}, {"1.5x", "1,5x", 1.5f}, {"2x", "2x", 2.0f},
    {"3x", "3x", 3.0f}, {"4x", "4x", 4.0f}, {"6x", "6x", 6.0f}, {"8x", "8x", 8.0f},
}};

constexpr std::array<uint32_t, 8> kPictureFps{RuntimeConfigFile::kPictureFpsLikeScreen, 0, 60, 120, 180, 240, 300, 360};

// Pictures per second, 0 for only those the game draws itself.
uint32_t PictureFps() {
    const uint32_t fps = kPictureFps[static_cast<size_t>(g_pictureFpsChoice)];
    if (fps != RuntimeConfigFile::kPictureFpsLikeScreen) return fps;
    const double screen = aurora_get_display_refresh_rate(); // 0 while unknown
    return static_cast<uint32_t>(std::clamp(std::round(screen), 60.0, 360.0));
}

// Again now and then: the window may have moved to another screen.
void ApplyPictureFps() {
    const uint32_t fps = PictureFps();
    if (fps == aurora_get_frame_interpolation_fps()) return;
    GX_SYNC_INLINE();
    aurora_set_frame_interpolation_fps(fps);
}

bool IsHighResolutionScale(float scale) {
    return std::fabs(scale - 6.0f) < 0.001f || std::fabs(scale - 8.0f) < 0.001f;
}

bool IsHighFrameRateMode() {
    return kPictureFps[static_cast<size_t>(g_pictureFpsChoice)] > 60;
}

void SetResolutionScale(float scale) {
    GX_SYNC_INLINE();
    g_resolutionScale = scale;
    VISetFrameBufferScale(scale);
    RuntimeConfigFile::SetResolutionMultiplier(scale);
}

void LimitResolutionForFrameRate() {
    if (IsHighFrameRateMode() && IsHighResolutionScale(g_resolutionScale)) {
        SetResolutionScale(4.0f);
    }
}

using ControllerNames::FindNativeButton;

uint32_t ConfiguredNativeButton(const NativeButtonItem& item, const std::string& token) {
    if (!PADIsAxisButton(item.nativeButton)) return item.nativeButton;
    const size_t separator = token.find('@');
    if (separator == std::string::npos) return item.nativeButton;
    uint32_t threshold = 0;
    const char* end = token.data() + token.size();
    const auto parsed = std::from_chars(token.data() + separator + 1, end, threshold);
    if (parsed.ec != std::errc{} || parsed.ptr != end || threshold < 1 || threshold > 100)
        return item.nativeButton;
    return PADAxisButtonIdentity(item.nativeButton) | (threshold << 8);
}

struct ControllerBindingPair {
    std::string primary;
    std::string secondary;
};


// Config values hold up to two comma-separated button names ("dpad_up" or
// "dpad_up,left_shoulder"); pressing either one counts as the GC button.
ControllerBindingPair SplitControllerBinding(const std::string& value) {
    const size_t comma = value.find(',');
    if (comma == std::string::npos) {
        return {ControllerNames::TrimToken(value), {}};
    }
    return {ControllerNames::TrimToken(value.substr(0, comma)), ControllerNames::TrimToken(value.substr(comma + 1))};
}

using ControllerNames::NativeButtonForValue;

std::string NativeBindingConfig(uint32_t binding) {
    std::string value = NativeButtonForValue(binding).configName;
    if (PADIsAxisButton(binding)) value += '@' + std::to_string(PADAxisButtonThreshold(binding));
    return value;
}


void ApplyDisplayMode() {
    aurora_set_display_mode(static_cast<AuroraDisplayMode>(g_displayMode));
    g_activeDisplayMode = g_displayMode = static_cast<int>(aurora_get_display_mode());
}

void SetTopBarVisible(bool visible) {
    if (g_topBarVisible == visible) {
        return;
    }
    g_topBarVisible = visible;
    g_setupOpened = visible;
    g_setupPage = setup_menu::kHome;
    if (!visible && g_startMenu.exchange(false, std::memory_order_acq_rel)) ApplyDisplayMode();
}

void ApplyConfiguredMappings() {
    for (uint32_t port = 0; port < PAD_MAX_CONTROLLERS; ++port) {
        const int32_t controllerIndex = PADGetIndexForPort(port);
        if (controllerIndex == g_configuredControllerIndices[port]) {
            continue;
        }
        g_configuredControllerIndices[port] = controllerIndex;
        if (controllerIndex < 0) {
            continue;
        }
        // The [controller] bindings are positional and describe whatever pad the
        // user set them up with (usually an Xbox layout: a = south), so they are
        // per-port overrides over a shared fallback. A Wii U Pro Controller has a
        // fixed, known layout (A on the east position) that aurora already maps
        // by name; applying configured bindings on top swaps A/B and X/Y.
        if (const char* name = PADGetNameForControllerIndex(static_cast<uint32_t>(controllerIndex));
            name != nullptr && std::string_view(name).find("Wii U Pro") != std::string_view::npos) {
            continue;
        }

        uint32_t count = 0;
        if (PADGetButtonMappings(port, &count) == nullptr || count != PAD_BUTTON_COUNT) {
            continue;
        }
        for (size_t i = 0; i < kControllerButtons.size(); ++i) {
            const auto& configured = RuntimeConfigFile::PortControllerButton(port, i);
            if (!configured) {
                continue;
            }
            const ControllerBindingPair binding = SplitControllerBinding(*configured);
            if (const NativeButtonItem* native = FindNativeButton(binding.primary)) {
                PADSetButtonMapping(port, PADButtonMapping{ConfiguredNativeButton(*native, binding.primary), kControllerButtons[i].padButton});
            } else {
                RT_LOG(RT_TAG_CONFIG) << "Unknown controller." << kControllerButtons[i].configKey
                          << " button '" << binding.primary << "'" << std::endl;
            }
            uint32_t altNative = PAD_NATIVE_BUTTON_INVALID;
            if (!binding.secondary.empty()) {
                if (const NativeButtonItem* native = FindNativeButton(binding.secondary)) {
                    altNative = ConfiguredNativeButton(*native, binding.secondary);
                } else {
                    RT_LOG(RT_TAG_CONFIG) << "Unknown controller." << kControllerButtons[i].configKey
                              << " secondary button '" << binding.secondary << "'" << std::endl;
                }
            }
            PADSetAltButtonMapping(port, PADButtonMapping{altNative, kControllerButtons[i].padButton});
        }
    }
}

bool g_wiiRemotesEnabled = RuntimeConfigFile::WiiRemotesEnabled();
const bool g_wiiRemotesAtLaunch = g_wiiRemotesEnabled;
bool g_wiiRemotesSaveFailed = false;
bool g_wiiAutoPair = RuntimeConfigFile::WiiAutoPairEnabled(true);
bool g_wiiSensorBarAbove = RuntimeConfigFile::WiiSensorBarAbove(false);
int g_wiiIrSensitivity = RuntimeConfigFile::WiiIrSensitivity(3);


float Scaled(float size) {
    return size * ImGui::GetIO().FontGlobalScale;
}

void CenterPrompt() {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
}

void PushMenuTextWrap() {
    ImGui::PushTextWrapPos(0.0f);
}

// SDL and the bindings name keys in English.
std::string KeyLabel(std::string name) {
    static constexpr std::pair<const char*, const char*> kGerman[] = {
        {"Mouse left", "Maus links"}, {"Mouse right", "Maus rechts"}, {"Mouse middle", "Maus Mitte"}, {"Mouse side 1", "Daumentaste 1"},
        {"Mouse side 2", "Daumentaste 2"}, {"Wheel up", "Rad vor"}, {"Wheel down", "Rad zur\xC3\xBC" "ck"}, {"Space", "Leertaste"},
        {"Return", "Enter"}, {"Backspace", "R\xC3\xBC" "cktaste"}, {"Home", "Pos1"}, {"End", "Ende"}, {"Insert", "Einfg"}, {"Delete", "Entf"},
        {"PageUp", "Bild auf"}, {"PageDown", "Bild ab"}, {"Left Shift", "Umschalt links"}, {"Right Shift", "Umschalt rechts"},
        {"Left Ctrl", "Strg links"}, {"Right Ctrl", "Strg rechts"}, {"Left Alt", "Alt links"}, {"Right Alt", "Alt Gr"}, {"CapsLock", "Feststelltaste"},
        {"Up", "Pfeil hoch"}, {"Down", "Pfeil runter"}, {"Left", "Pfeil links"}, {"Right", "Pfeil rechts"},
        {"D-pad up", "Kreuz hoch"}, {"D-pad down", "Kreuz runter"}, {"D-pad left", "Kreuz links"}, {"D-pad right", "Kreuz rechts"}};
    if (SCGetLanguage_HLE() != 1 && (name == "Left stick" || name == "Right stick")) return name == "Left stick" ? "L3" : "R3"; // pressed in, not moved
    for (const auto& [english, german] : kGerman) {
        if (name == english) return L(english, german);
    }
    return name;
}

const char* NextStart() {
    return L("Takes effect with the next start of the program.", "Gilt ab dem n\xC3\xA4" "chsten Start des Programms.");
}

std::string WiiRemoteLabel(const Wiimote::SlotInfo& info) {
    std::string label = info.model;
    if (!info.extension.empty()) {
        label += " + " + info.extension;
    }
    return label;
}

// Pairing, the console's Wii Remote settings and the driver switch; applies to every remote.
void DrawWiiRemoteSetup() {
    setup_menu::Section(L("Real Wii Remote (Bluetooth)", "Echte Wii-Fernbedienung (Bluetooth)"));
    if (const std::string notice = Wiimote::PlatformNotice(); !notice.empty()) setup_menu::Note(notice.c_str());
    const Wiimote::PairingInfo pairing = Wiimote::Pairing();
    if (pairing.supported) {
        if (setup_menu::Button(L("Connect a Wii Remote", "Wii-Fernbedienung verbinden"),
                               pairing.searching ? L("Searching...", "Suche l\xC3\xA4uft ...") : L("Search", "Suchen"))) {
            Wiimote::StartPairing();
        }
        setup_menu::Help(L("Press the red SYNC button on the remote, or 1 and 2 together. The search takes a minute. "
                           "A remote that was connected before only needs any button.",
                           "Den roten SYNC-Knopf der Fernbedienung dr\xC3\xBC" "cken oder 1 und 2 zusammen. Gesucht wird eine Minute lang. "
                           "War sie schon einmal verbunden, reicht ein beliebiger Knopf."));
        if (!pairing.searching && !pairing.status.empty()) setup_menu::Note(pairing.status.c_str());
    } else if (g_wiiRemotesEnabled) {
        setup_menu::Note(L("Pair the Wii Remote in the Bluetooth settings of the system, then press any button on it.",
                           "Die Fernbedienung in den Bluetooth-Einstellungen des Systems koppeln, dann einen Knopf darauf dr\xC3\xBC" "cken."));
    }
    if (setup_menu::Toggle(L("Look for remotes automatically", "Automatisch danach suchen"), &g_wiiAutoPair)) {
        RuntimeConfigFile::SetWiiAutoPairEnabled(g_wiiAutoPair);
    }
    setup_menu::Help(L("Searches as long as none is connected. This can briefly disturb Bluetooth headphones.",
                       "Sucht, solange keine verbunden ist. Das kann Bluetooth-Kopfh\xC3\xB6rer kurz st\xC3\xB6ren."));
    int above = g_wiiSensorBarAbove ? 1 : 0;
    if (setup_menu::Choice(L("Sensor bar", "Sensorleiste"), &above,
                           std::array{L("Below the screen", "Unter dem Bild"), L("Above the screen", "\xC3\x9C" "ber dem Bild")})) {
        g_wiiSensorBarAbove = above == 1;
        RuntimeConfigFile::SetWiiSensorBarAbove(g_wiiSensorBarAbove);
    }
    setup_menu::Help(NextStart());
    if (setup_menu::Slider(L("Pointer sensitivity", "Empfindlichkeit des Zeigers"), &g_wiiIrSensitivity, 1, 5, 1, "%d")) {
        RuntimeConfigFile::SetWiiIrSensitivity(g_wiiIrSensitivity);
    }
    setup_menu::Help(NextStart());
    if (setup_menu::Toggle(L("Use Wii Remotes", "Wii-Fernbedienungen benutzen"), &g_wiiRemotesEnabled)) {
        g_wiiRemotesSaveFailed = !RuntimeConfigFile::SetWiiRemotesEnabled(g_wiiRemotesEnabled);
        if (g_wiiRemotesSaveFailed) g_wiiRemotesEnabled = !g_wiiRemotesEnabled;
        g_restartPromptOpen = g_wiiRemotesEnabled != g_wiiRemotesAtLaunch && !g_wiiRemotesSaveFailed;
    }
    setup_menu::Help(NextStart());
    if (g_wiiRemotesSaveFailed) setup_menu::Note(L("Could not save this setting to Config.toml.", "Config.toml lie\xC3\x9F sich nicht speichern."));
}

// The Wii Remote the game has on this player's channel.
void DrawWiiRemoteDetails(uint32_t port, const Wiimote::SlotInfo& info) {
    ImGui::Text("%s", WiiRemoteLabel(info).c_str());
    if (info.battery >= 0) {
        ImGui::SameLine();
        ImGui::TextDisabled("Battery %d/4", info.battery);
    }
    PushMenuTextWrap();
    if (info.asleep) {
        ImGui::TextUnformatted("Disconnected by the game. Press any button on it to reconnect.");
    } else if (info.link == Bluetooth::LinkState::Ready) {
        ImGui::TextUnformatted("The game reads it like a real Wii Remote. Nothing to set up.");
    } else {
        ImGui::TextUnformatted("Connecting to the game...");
    }
    ImGui::PopTextWrapPos();
    if (!info.asleep && ImGui::Button("Disconnect")) {
        Wiimote::Disconnect(port);
    }
}

const char* KeyBindingName(int scancode) {
    switch (scancode) {
    case PAD_KEY_MOUSE_LEFT: return "Mouse left";
    case PAD_KEY_MOUSE_RIGHT: return "Mouse right";
    case PAD_KEY_MOUSE_MIDDLE: return "Mouse middle";
    case PAD_KEY_MOUSE_X1: return "Mouse side 1";
    case PAD_KEY_MOUSE_X2: return "Mouse side 2";
    case PAD_KEY_INVALID: return "Unmapped";
    default:
        return scancode >= 0 && scancode < SDL_SCANCODE_COUNT
            ? SDL_GetScancodeName(static_cast<SDL_Scancode>(scancode)) : "Unknown";
    }
}

enum class RebindKind { KeyboardButton, KeyboardAxis, Controller, MuteHotkey, RemoteKey, RemotePad };
struct RebindState {
    bool active = false;
    bool openPopup = false;
    RebindKind kind{};
    uint32_t port = 0;
    uint16_t target = 0;
    bool secondary = false;
    SDL_JoystickID instance = 0;
    Clock::time_point deadline{};
    std::string label;
    std::array<bool, SDL_SCANCODE_COUNT> keys{};
    uint32_t mouse = 0;
    std::array<bool, SDL_GAMEPAD_BUTTON_COUNT> buttons{};
    std::array<bool, SDL_GAMEPAD_AXIS_COUNT> axesReady{};
} g_rebind;

// The virtual remote listens to the first gamepad.
SDL_Gamepad* FirstGamepad() {
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    SDL_Gamepad* pad = nullptr;
    for (int i = 0; ids != nullptr && i < count && pad == nullptr; ++i) pad = SDL_GetGamepadFromID(ids[i]);
    SDL_free(ids);
    return pad;
}

bool IsRemote(RebindKind kind) { return kind == RebindKind::RemoteKey || kind == RebindKind::RemotePad; }

void BeginRebind(RebindKind kind, uint16_t target, const char* label, bool secondary = false) {
    g_rebind = {};
    g_rebind.active = true;
    g_rebind.openPopup = true;
    g_rebind.kind = kind;
    g_rebind.port = static_cast<uint32_t>(g_controllerPort);
    g_rebind.target = target;
    g_rebind.secondary = secondary;
    g_rebind.label = label;
    g_rebind.deadline = Clock::now() + std::chrono::seconds(10);
    int count = 0;
    const bool* keys = SDL_GetKeyboardState(&count);
    std::copy_n(keys, std::min(count, static_cast<int>(g_rebind.keys.size())), g_rebind.keys.begin());
    g_rebind.mouse = SDL_GetMouseState(nullptr, nullptr);
    const int index = PADGetIndexForPort(g_rebind.port);
    if (kind == RebindKind::RemotePad || (kind == RebindKind::Controller && index >= 0)) {
        if (auto* pad = kind == RebindKind::RemotePad ? FirstGamepad() : PADGetSDLGamepadForIndex(index)) {
            g_rebind.instance = SDL_GetGamepadID(pad);
            for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i)
                g_rebind.buttons[i] = SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(i));
            for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; ++i)
                g_rebind.axesReady[i] = std::abs(static_cast<int>(SDL_GetGamepadAxis(pad, static_cast<SDL_GamepadAxis>(i)))) < 8000;
        }
    }
}

void CompleteRebind(uint32_t value) {
    const auto& capture = g_rebind;
    if (IsRemote(capture.kind)) { // target is action * 4 + slot
        Wiimote::Bindings::Set(capture.target / 4, static_cast<Wiimote::Bindings::Slot>(capture.target % 4),
                               static_cast<int>(value));
        g_rebind.active = false;
        return;
    }
    if (capture.kind == RebindKind::Controller) {
        const int index = PADGetIndexForPort(capture.port);
        auto* pad = index >= 0 ? PADGetSDLGamepadForIndex(index) : nullptr;
        if (pad == nullptr || SDL_GetGamepadID(pad) != capture.instance) {
            g_rebind.active = false;
            return;
        }
        if (capture.secondary) PADSetAltButtonMapping(capture.port, {value, capture.target});
        else PADSetButtonMapping(capture.port, {value, capture.target});
        uint32_t count = 0, altCount = 0;
        auto* primary = PADGetButtonMappings(capture.port, &count);
        auto* alternate = PADGetAltButtonMappings(capture.port, &altCount);
        uint32_t primaryValue = PAD_NATIVE_BUTTON_INVALID, alternateValue = PAD_NATIVE_BUTTON_INVALID;
        for (uint32_t i = 0; i < count; ++i)
            if (primary[i].padButton == capture.target) primaryValue = primary[i].nativeButton;
        for (uint32_t i = 0; i < altCount; ++i)
            if (alternate[i].padButton == capture.target) alternateValue = alternate[i].nativeButton;
        std::string config = NativeBindingConfig(primaryValue);
        if (alternateValue != PAD_NATIVE_BUTTON_INVALID) config += ',' + NativeBindingConfig(alternateValue);
        for (size_t i = 0; i < kControllerButtons.size(); ++i)
            if (kControllerButtons[i].padButton == capture.target)
                RuntimeConfigFile::SetPortControllerButton(capture.port, i, config);
    } else if (capture.kind == RebindKind::MuteHotkey) {
        g_muteHotkey = static_cast<int32_t>(value);
        RuntimeConfigFile::SetMuteHotkey(g_muteHotkey);
        g_rebind.active = false;
        return;
    } else if (capture.kind == RebindKind::KeyboardButton) {
        PADSetKeyButtonBinding(capture.port, {static_cast<int32_t>(value), capture.target});
    } else {
        PADSetKeyAxisBinding(capture.port, {static_cast<int32_t>(value), capture.target, 1});
    }
    PADSerializeMappings();
    g_rebind.active = false;
}

float PromptEdge() { return ImGui::GetIO().DisplaySize.y * 0.025f; }

bool BeginPrompt(const char* title, bool* open) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(PromptEdge() * 1.4f, PromptEdge()));
    const bool shown = ImGui::BeginPopupModal(title, open, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    return shown;
}

void DrawRebindPrompt() {
    if (g_rebind.openPopup) {
        ImGui::OpenPopup(L("New key", "Neue Taste"));
        g_rebind.openPopup = false;
    }
    CenterPrompt();
    const float edge = PromptEdge();
    if (!BeginPrompt(L("New key", "Neue Taste"), &g_rebind.active)) {
        g_rebind.active = false;
        return;
    }
    if (g_rebind.active) {
        ImGui::Text("%s: %s", L("New key for", "Neue Taste f\xC3\xBCr"), g_rebind.label.c_str());
        const bool remote = IsRemote(g_rebind.kind);
        const bool gamepad = g_rebind.kind == RebindKind::Controller || g_rebind.kind == RebindKind::RemotePad;
        ImGui::TextUnformatted(g_rebind.kind == RebindKind::RemoteKey
            ? L("Press a key, click a mouse button or turn the wheel.", "Taste dr\xC3\xBC" "cken, Maustaste klicken oder Mausrad drehen.")
            : g_rebind.kind == RebindKind::RemotePad
            ? (g_rebind.instance == 0 ? L("No gamepad connected.", "Kein Gamepad verbunden.") : L("Press a gamepad button or pull a trigger.", "Knopf am Gamepad dr\xC3\xBC" "cken oder Schultertaste ziehen."))
            : g_rebind.kind == RebindKind::Controller
            ? "Press a controller button, pull a trigger, or move a stick."
            : g_rebind.kind == RebindKind::MuteHotkey
                ? L("Press a key.", "Taste dr\xC3\xBC" "cken.")
                : "Press a keyboard key or click a mouse button.");
        const float remaining = std::chrono::duration<float>(g_rebind.deadline - Clock::now()).count();
        ImGui::Text(remote ? L("Stays as it is in %d seconds", "Bleibt in %d Sekunden, wie es ist") : L("Unmapped in %d seconds", "In %d Sekunden unbelegt"), std::max(0, static_cast<int>(std::ceil(remaining))));
        ImGui::Dummy(ImVec2(0.0f, edge * 0.3f));
        const bool clear = ImGui::Button(L("Leave empty", "Leer lassen"));
        ImGui::SameLine(0.0f, edge);
        if (ImGui::Button(L("Cancel", "Abbrechen"))) g_rebind.active = false;
        // UI clicks must not become mouse bindings (buttons activate on release).
        const bool overControl = ImGui::IsAnyItemHovered();
        if (g_rebind.active && remote && !clear && remaining <= 0.0f) {
            g_rebind.active = false;
        } else if (g_rebind.active && (clear || remaining <= 0.0f)) {
            CompleteRebind(g_rebind.kind == RebindKind::Controller ? PAD_NATIVE_BUTTON_DISABLED
                                                                  : static_cast<uint32_t>(PAD_KEY_INVALID));
        } else if (g_rebind.active && SDL_GetKeyboardFocus() != nullptr && !gamepad) {
            int count = 0;
            const bool* keys = SDL_GetKeyboardState(&count);
            for (int i = 1; i < std::min(count, static_cast<int>(SDL_SCANCODE_COUNT)) && g_rebind.active; ++i) {
                if (keys[i] && !g_rebind.keys[i] && i != SDL_SCANCODE_F10) CompleteRebind(i);
                g_rebind.keys[i] = keys[i];
            }
            const uint32_t mouse = SDL_GetMouseState(nullptr, nullptr);
            constexpr int kImGuiButton[] = {0, 2, 1, 3, 4}; // SDL counts left, middle, right
            for (int i = 1; i <= 5 && g_rebind.active; ++i)
                if (!overControl && g_rebind.kind != RebindKind::MuteHotkey &&
                    // A tap can be over before this looks at the button, ImGui counts it from the events.
                    ((mouse & ~g_rebind.mouse & (1u << (i - 1))) != 0 || ImGui::IsMouseClicked(kImGuiButton[i - 1]))) CompleteRebind(static_cast<uint32_t>(-i - 1));
            g_rebind.mouse = mouse;
        } else if (g_rebind.active && SDL_GetKeyboardFocus() != nullptr && gamepad) {
            auto* pad = SDL_GetGamepadFromID(g_rebind.instance);
            if (pad != nullptr) {
                for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT && g_rebind.active; ++i) {
                    const bool pressed = SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(i));
                    if (pressed && !g_rebind.buttons[i]) CompleteRebind(i);
                    g_rebind.buttons[i] = pressed;
                }
                for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT && g_rebind.active; ++i) {
                    const int value = SDL_GetGamepadAxis(pad, static_cast<SDL_GamepadAxis>(i));
                    if (std::abs(value) < 8000) g_rebind.axesReady[i] = true;
                    const bool trigger = i == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || i == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
                    if (remote && !trigger) continue; // the sticks have their own use
                    if (g_rebind.axesReady[i] && std::abs(value) >= 16384)
                        CompleteRebind(remote ? static_cast<uint32_t>(Wiimote::Bindings::kPadAxis + i) :PADEncodeAxisButton(i, value < 0));
                }
            }
        }
    }
    if (!g_rebind.active) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void DrawKeyBinding(const char* label, int scancode, RebindKind kind, uint16_t target,
                    float width = Scaled(220.0f)) {
    const std::string caption = std::string(KeyBindingName(scancode)) + "##binding";
    if (ImGui::Button(caption.c_str(), ImVec2(width, 0.0f))) BeginRebind(kind, target, label);
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::TextUnformatted(label);

}

void ApplyKeyboardPreset(uint32_t port) {
    const std::array<int, PAD_BUTTON_COUNT> keys = {
        PAD_KEY_MOUSE_LEFT, SDL_SCANCODE_SPACE, SDL_SCANCODE_E, SDL_SCANCODE_Q,
        SDL_SCANCODE_RETURN, PAD_KEY_MOUSE_MIDDLE, SDL_SCANCODE_LSHIFT, PAD_KEY_MOUSE_RIGHT,
        SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
    };
    for (size_t i = 0; i < keys.size(); ++i)
        PADSetKeyButtonBinding(port, {keys[i], kControllerButtons[i].padButton});
    const std::array<int, PAD_AXIS_COUNT> axes = {
        SDL_SCANCODE_D, SDL_SCANCODE_A, SDL_SCANCODE_W, SDL_SCANCODE_S,
        SDL_SCANCODE_L, SDL_SCANCODE_J, SDL_SCANCODE_I, SDL_SCANCODE_K,
        SDL_SCANCODE_LSHIFT, PAD_KEY_MOUSE_RIGHT,
    };
    uint32_t axisCount = 0;
    auto* mappings = PADGetKeyAxisBindings(port, &axisCount);
    for (uint32_t i = 0; i < axisCount; ++i)
        PADSetKeyAxisBinding(port, {axes[i], mappings[i].padAxis, 1});
    PADSerializeMappings();
}

bool KeyboardActive(uint32_t port) {
    uint32_t count = 0;
    return PADGetKeyButtonBindings(port, &count) != nullptr;
}

void SetKeyboardActive(uint32_t port, bool active) {
    if (KeyboardActive(port) == active) return;
    PADSetKeyboardActive(port, active);
    PADSerializeMappings();
    uint32_t count = 0;
    auto* buttons = PADGetKeyButtonBindings(port, &count);
    if (active && buttons != nullptr && std::all_of(buttons, buttons + count, [](const auto& binding) {
            return binding.scancode == PAD_KEY_INVALID;
        })) {
        ApplyKeyboardPreset(port);
    }
}

void DrawKeyboardSettings(uint32_t port) {
    PushMenuTextWrap();
    ImGui::TextUnformatted("Default: WASD to steer, mouse left to accelerate, Space to brake.");
    ImGui::PopTextWrapPos();
    if (!ImGui::CollapsingHeader("Customize keys")) return;
    ImGui::Indent();
    if (ImGui::Button("Reset to WASD + mouse")) ApplyKeyboardPreset(port);
    uint32_t count = 0;
    auto* buttons = PADGetKeyButtonBindings(port, &count);
    ImGui::SeparatorText("Buttons");
    for (uint32_t i = 0; buttons != nullptr && i < count; ++i) {
        ImGui::PushID(static_cast<int>(i));
        DrawKeyBinding(PADGetButtonName(buttons[i].padButton), buttons[i].scancode, RebindKind::KeyboardButton,
                       buttons[i].padButton);
        ImGui::PopID();
    }
    ImGui::SeparatorText("Sticks and triggers");
    uint32_t axisCount = 0;
    auto* axes = PADGetKeyAxisBindings(port, &axisCount);
    for (uint32_t i = 0; axes != nullptr && i < axisCount; ++i) {
        ImGui::PushID(static_cast<int>(count + i));
        const char* direction = PADGetAxisDirectionLabel(axes[i].padAxis);
        const std::string label = std::string(PADGetAxisName(axes[i].padAxis)) + " " +
                                  (direction != nullptr ? direction : "");
        DrawKeyBinding(label.c_str(), axes[i].scancode, RebindKind::KeyboardAxis, axes[i].padAxis);
        ImGui::PopID();
    }
    ImGui::Unindent();
}

int ExpressionResizeCallback(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* text = static_cast<std::string*>(data->UserData);
        text->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = text->data();
    }
    return 0;
}

void DrawExpressionSettings() {
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + Scaled(440.0f));
    ImGui::TextDisabled(
        "Optional. An expression overrides nothing: its result is combined with the "
        "button mapping above. Operators ! & | ^ and functions if, min, max, clamp, "
        "timer, toggle, hold, tap, pulse, smooth, deadzone behave as they do in Dolphin.");
    ImGui::PopTextWrapPos();

    static std::array<std::string, InputBindings::kControls.size()> errors;
    static std::array<std::string, InputBindings::kControls.size()> buffers;
    static std::string importStatus;
    static int loadedPort = -1;
    static bool reloadBuffers = true;
    const auto port = static_cast<uint32_t>(g_controllerPort);

    if (loadedPort != g_controllerPort || reloadBuffers) {
        for (size_t i = 0; i < buffers.size(); ++i) {
            buffers[i] = InputBindings::GetExpression(port, i);
        }
        errors.fill(std::string());
        loadedPort = g_controllerPort;
        reloadBuffers = false;
    }

    if (ImGui::Button("Import from Dolphin")) {
        const std::string path = InputBindings::DefaultDolphinConfigPath();
        std::string summary;
        std::string error;
        if (InputBindings::ImportDolphinConfig(path, g_controllerPort + 1, port, summary, error) < 0) {
            importStatus = error;
        } else {
            importStatus = summary;
            errors.fill(std::string());
            reloadBuffers = true;
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Reads [GCPad%d] from %%APPDATA%%\\Dolphin Emulator\\Config\\GCPadNew.ini,\n"
                          "or GCPadNew.ini next to the executable.", g_controllerPort + 1);
    }
    if (!importStatus.empty()) {
        ImGui::TextDisabled("%s", importStatus.c_str());
    }

    for (size_t i = 0; i < InputBindings::kControls.size(); ++i) {
        ImGui::PushID(static_cast<int>(i) + 2000);
        std::string& text = buffers[i];
        ImGui::SetNextItemWidth(Scaled(300.0f));
        if (ImGui::InputText(InputBindings::kControls[i].label, text.data(), text.capacity() + 1,
                             ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackResize,
                             ExpressionResizeCallback, &text)) {
            std::string error;
            errors[i] = InputBindings::SetExpression(port, i, text, error) ? std::string() : error;
        }
        if (InputBindings::IsActive(port, i)) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), "active");
        }
        if (!errors[i].empty()) {
            ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.3f, 1.0f), "%s", errors[i].c_str());
        }
        ImGui::PopID();
    }
}

void DrawRumbleSettings() {
    if (setup_menu::Toggle(L("Vibration", "Vibration"), &g_rumbleEnabled)) {
        PAD_HLE_SetRumbleEnabled(g_rumbleEnabled);
        RuntimeConfigFile::SetRumbleEnabled(g_rumbleEnabled);
        if (!g_rumbleEnabled) {
            // Stop whatever is already running: the game will not send another
            // motor command until its own state machine decides to.
            constexpr std::array<uint32_t, PAD_MAX_CONTROLLERS> stopAll{
                PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD,
            };
            PADControlAllMotors(stopAll.data());
        }
    }
}

const char* TrickDirectionLabel(MotionTrick::Direction direction) {
    switch (direction) {
    case MotionTrick::Direction::Up: return "up";
    case MotionTrick::Direction::Down: return "down";
    case MotionTrick::Direction::Left: return "left";
    case MotionTrick::Direction::Right: return "right";
    default: return "";
    }
}

void DrawMotionTrickSettings(uint32_t port) {
    const MotionTrick::PortStatus status = MotionTrick::Status(port);
    const bool hasMotion = MotionTrick::PortHasMotion(port) && !status.sensorsUnavailable;
    bool enabled = MotionTrick::Enabled();
    ImGui::BeginDisabled(!hasMotion && !enabled);
    if (ImGui::Checkbox("Shake to trick", &enabled)) {
        MotionTrick::SetEnabled(enabled);
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip(hasMotion
            ? "Flick the controller to trick off ramps, or to wheelie on a bike, like shaking a Wii Remote.\n"
              "The flick direction picks the trick. The D-pad keeps working. Applies to every player."
            : "Steam Input can hide a controller's motion sensor; turn it off for this game to use it here.");
    }
    if (!hasMotion) {
        ImGui::SameLine();
        ImGui::TextDisabled("(no motion sensor)");
        return;
    }
    if (!enabled) {
        return;
    }

    ImGui::Indent();
    int sensitivity = MotionTrick::Sensitivity();
    ImGui::SetNextItemWidth(Scaled(160.0f));
    if (ImGui::SliderInt("Sensitivity##motion", &sensitivity, MotionTrick::kMinSensitivity,
                         MotionTrick::kMaxSensitivity, "%d", ImGuiSliderFlags_AlwaysClamp)) {
        MotionTrick::SetSensitivity(sensitivity);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Higher reacts to smaller flicks. Lower it if you trick or wheelie by accident while steering.");
    }

    constexpr float kMeterScale = 1.5f;
    const ImVec2 meterPos = ImGui::GetCursorScreenPos();
    const ImVec2 meterSize(Scaled(160.0f), ImGui::GetFrameHeight() * 0.6f);
    ImGui::ProgressBar(std::min(status.intensity / kMeterScale, 1.0f), meterSize, "");
    const float thresholdX = meterPos.x + meterSize.x / kMeterScale;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(thresholdX, meterPos.y), ImVec2(thresholdX, meterPos.y + meterSize.y),
                                        ImGui::GetColorU32(ImGuiCol_Text), 2.0f);
    ImGui::SameLine();
    const bool recent = status.lastTrick != MotionTrick::Direction::None &&
                        MotionTrick::NowUs() - status.lastTrickUs < 700'000;
    if (recent) {
        ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), "Trick! (%s)", TrickDirectionLabel(status.lastTrick));
    } else {
        ImGui::TextDisabled("Flick to test");
    }
    ImGui::Unindent();
}

void DrawGamepadMapping(uint32_t port) {
    uint32_t mappingCount = 0;
    PADButtonMapping* mappings = PADGetButtonMappings(port, &mappingCount);
    if (mappings == nullptr || mappingCount != PAD_BUTTON_COUNT) {
        return;
    }

    uint32_t altMappingCount = 0;
    PADButtonMapping* altMappings = PADGetAltButtonMappings(port, &altMappingCount);

    const auto writeBinding = [port](size_t index, uint32_t primaryNative, uint32_t altNative) {
        std::string value = NativeBindingConfig(primaryNative);
        if (altNative != PAD_NATIVE_BUTTON_INVALID) {
            value += ',';
            value += NativeBindingConfig(altNative);
        }
        RuntimeConfigFile::SetPortControllerButton(port, index, value);
    };

    // Which rows show the second-binding button without one being bound yet;
    // reset when the user switches ports so a stale "+" click doesn't linger.
    static std::array<bool, PAD_BUTTON_COUNT> altRowExpanded{};
    static int altRowExpandedPort = -1;
    if (altRowExpandedPort != static_cast<int>(port)) {
        altRowExpandedPort = static_cast<int>(port);
        altRowExpanded.fill(false);
    }

    ImGui::TextUnformatted("Layout:");
    ImGui::SameLine();
    if (ImGui::SmallButton("GameCube")) {
        PADRestoreDefaultMapping(port);
        uint32_t restoredCount = 0;
        if (PADButtonMapping* restored = PADGetButtonMappings(port, &restoredCount)) {
            for (size_t i = 0; i < kControllerButtons.size(); ++i) {
                const auto it = std::find_if(restored, restored + restoredCount, [&](const PADButtonMapping& mapping) {
                    return mapping.padButton == kControllerButtons[i].padButton;
                });
                if (it != restored + restoredCount) {
                    RuntimeConfigFile::SetPortControllerButton(port, i, NativeButtonForValue(it->nativeButton).configName);
                }
            }
        }
        altRowExpanded.fill(false);
        PADSerializeMappings();
        mappings = PADGetButtonMappings(port, &mappingCount);
    }
    const auto applyPreset = [&](const std::array<const char*, PAD_BUTTON_COUNT>& preset) {
        for (size_t i = 0; i < kControllerButtons.size(); ++i) {
            if (const NativeButtonItem* native = FindNativeButton(preset[i])) {
                PADSetButtonMapping(port, PADButtonMapping{native->nativeButton, kControllerButtons[i].padButton});
                PADSetAltButtonMapping(port,
                                       PADButtonMapping{PAD_NATIVE_BUTTON_INVALID, kControllerButtons[i].padButton});
                RuntimeConfigFile::SetPortControllerButton(port, i, preset[i]);
            }
        }
        altRowExpanded.fill(false);
        PADSerializeMappings();
        mappings = PADGetButtonMappings(port, &mappingCount);
    };
    ImGui::SameLine();
    if (ImGui::SmallButton("Classic Controller Pro")) {
        applyPreset(kClassicProPreset);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("PlayStation")) {
        applyPreset(kPlayStationPreset);
    }

    ImGui::TextDisabled("Click a binding, then press the input to use. Triggers: LT/L2, RT/R2.");
    ImGui::TextDisabled("Bindings are saved for this port; ports never rebound use the shared mapping.");
    const float bindingWidth = ImGui::CalcTextSize("Right shoulder (RB / R1)").x +
                               ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.x * 2.0f;
    const float bindingX = ImGui::GetCursorPosX() + ImGui::CalcTextSize("D-pad Right").x +
                           ImGui::GetStyle().ItemSpacing.x * 2.0f;
    for (size_t i = 0; i < kControllerButtons.size(); ++i) {
        auto mappingIt = std::find_if(mappings, mappings + mappingCount, [&](const PADButtonMapping& mapping) {
            return mapping.padButton == kControllerButtons[i].padButton;
        });
        if (mappingIt == mappings + mappingCount) {
            continue;
        }
        PADButtonMapping* altIt = nullptr;
        if (altMappings != nullptr && altMappingCount == PAD_BUTTON_COUNT) {
            const auto it = std::find_if(altMappings, altMappings + altMappingCount, [&](const PADButtonMapping& mapping) {
                return mapping.padButton == kControllerButtons[i].padButton;
            });
            if (it != altMappings + altMappingCount) {
                altIt = it;
            }
        }

        const NativeButtonItem& current = NativeButtonForValue(mappingIt->nativeButton);
        ImGui::PushID(static_cast<int>(i));
        const auto drawThreshold = [&](PADButtonMapping* mapping, bool secondary) {
            if (!PADIsAxisButton(mapping->nativeButton)) return;
            int threshold = static_cast<int>(PADAxisButtonThreshold(mapping->nativeButton));
            ImGui::SetNextItemWidth(bindingWidth);
            if (ImGui::SliderInt(secondary ? "##altThreshold" : "##primaryThreshold", &threshold,
                                 1, 100, "Threshold: %d%%", ImGuiSliderFlags_AlwaysClamp)) {
                const PADButtonMapping updated = {
                    PADAxisButtonIdentity(mapping->nativeButton) | (static_cast<uint32_t>(threshold) << 8),
                    mapping->padButton,
                };
                if (secondary) PADSetAltButtonMapping(port, updated);
                else PADSetButtonMapping(port, updated);
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                writeBinding(i, mappingIt->nativeButton,
                             altIt != nullptr ? altIt->nativeButton : PAD_NATIVE_BUTTON_INVALID);
                PADSerializeMappings();
            }
        };
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(kControllerButtons[i].label);
        ImGui::SameLine(bindingX);
        ImGui::BeginGroup();
        const std::string primaryCaption = std::string(current.label) + "##primary";
        if (ImGui::Button(primaryCaption.c_str(), ImVec2(bindingWidth, 0.0f))) {
            BeginRebind(RebindKind::Controller, kControllerButtons[i].padButton, kControllerButtons[i].label);
        }
        drawThreshold(mappingIt, false);
        ImGui::EndGroup();
        if (altIt != nullptr) {
            const bool altBound = altIt->nativeButton != PAD_NATIVE_BUTTON_INVALID;
            if (!altBound && !altRowExpanded[i]) {
                ImGui::SameLine();
                if (ImGui::SmallButton("+")) {
                    altRowExpanded[i] = true;
                    BeginRebind(RebindKind::Controller, kControllerButtons[i].padButton, kControllerButtons[i].label, true);
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Add a second binding; pressing either one works");
                }
            } else {
                ImGui::SameLine();
                ImGui::TextUnformatted("or");
                ImGui::SameLine();
                ImGui::BeginGroup();
                const char* altLabel = altBound ? NativeButtonForValue(altIt->nativeButton).label : "None";
                const std::string altCaption = std::string(altLabel) + "##alt";
                if (ImGui::Button(altCaption.c_str(), ImVec2(bindingWidth, 0.0f))) {
                    BeginRebind(RebindKind::Controller, kControllerButtons[i].padButton, kControllerButtons[i].label, true);
                }
                drawThreshold(altIt, true);
                ImGui::EndGroup();
            }
        }
        ImGui::PopID();
    }
}

std::string ControllerLabel(uint32_t index) {
    const char* name = PADGetNameForControllerIndex(index);
    return name != nullptr ? name : "Unknown controller";
}

// One row per player: the device combo replaces separate assign/unassign/keyboard controls.
void DrawPlayerRow(uint32_t port) {
    const bool keyboard = KeyboardActive(port);
    const int32_t assigned = PADGetIndexForPort(port);
    std::string preview = "None";
    if (keyboard) {
        preview = "Keyboard and mouse";
    } else if (assigned >= 0) {
        preview = ControllerLabel(static_cast<uint32_t>(assigned));
    } else if (const Wiimote::SlotInfo remote = Wiimote::Slot(port); remote.attached) {
        preview = WiiRemoteLabel(remote);
    }

    ImGui::PushID(static_cast<int>(port));
    const std::string label = "Player " + std::to_string(port + 1);
    ImGui::AlignTextToFramePadding();
    if (ImGui::RadioButton(label.c_str(), g_controllerPort == static_cast<int>(port))) {
        g_controllerPort = static_cast<int>(port);
    }
    ImGui::SameLine(ImGui::GetStyle().WindowPadding.x + ImGui::CalcTextSize("Player 0").x + ImGui::GetFrameHeight() + Scaled(16.0f));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##device", preview.c_str())) {
        g_controllerPort = static_cast<int>(port);
        if (ImGui::Selectable("None", !keyboard && assigned < 0)) {
            SetKeyboardActive(port, false);
            PADClearPort(port);
            g_configuredControllerIndices.fill(std::numeric_limits<int32_t>::min());
        }
        const uint32_t controllerCount = PADCount();
        for (uint32_t index = 0; index < controllerCount; ++index) {
            std::string item = ControllerLabel(index);
            for (uint32_t other = 0; other < PAD_MAX_CONTROLLERS; ++other) {
                if (other != port && PADGetIndexForPort(other) == static_cast<s32>(index)) {
                    item += " (Player " + std::to_string(other + 1) + ")";
                    break;
                }
            }
            ImGui::PushID(static_cast<int>(index));
            if (ImGui::Selectable(item.c_str(), !keyboard && assigned == static_cast<int32_t>(index))) {
                SetKeyboardActive(port, false);
                PADSetPortForIndex(index, port);
                g_configuredControllerIndices.fill(std::numeric_limits<int32_t>::min());
                ApplyConfiguredMappings();
            }
            ImGui::PopID();
        }
        if (ImGui::Selectable("Keyboard and mouse", keyboard)) {
            SetKeyboardActive(port, true);
        }
        ImGui::EndCombo();
    }
    ImGui::PopID();
}

// The keys of the device used last, as the hints in the game show them.
control_hint::Controls HintControls() {
    using namespace Wiimote::Bindings;
    control_hint::Controls c;
    SDL_Gamepad* pad = FirstGamepad();
    c.pad = pad != nullptr && Wiimote::GamepadUsedLast();
    c.swingWithA = SwingWithA();
    const SDL_GamepadType type = c.pad ? SDL_GetGamepadType(pad) : SDL_GAMEPAD_TYPE_UNKNOWN;
    const bool playStation = type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5;
    const auto code = [&](uint64_t control) {
        for (int a = 0; a < kActionCount; ++a) {
            if (Actions()[static_cast<size_t>(a)].control != control) continue;
            if (c.pad) return Get(a, kPad);
            return Get(a, kKey1) != kNone ? Get(a, kKey1) : Get(a, kKey2);
        }
        return kNone;
    };
    const auto key = [&](uint64_t control) -> control_hint::Key {
        const int which = code(control);
        if (which == kNone) return {};
        std::string label = KeyLabel(Label(c.pad ? kPad : kKey1, which));
        if (const size_t bar = label.find(" / "); bar != std::string::npos) label = playStation ? label.substr(bar + 3) : label.substr(0, bar);
        return {label, c.pad ? 0 : which == kMouseLeft ? 1 : which == kMouseMiddle ? 2 : which == kMouseRight ? 3 : 0};
    };
    c.a = key(Wiimote::RemoteButton::A);
    c.one = key(Wiimote::RemoteButton::One);
    c.two = key(Wiimote::RemoteButton::Two);
    c.minus = key(Wiimote::RemoteButton::Minus);
    c.tilt = key(kTiltByHand);
    c.shake = key(kShake);
    c.upright = key(kUpright);
    c.sideways = key(kSideways);
    c.thrust = key(kThrust);
    // Two and four keys that belong together become one name.
    const auto wheel = [](int which) { return which == kWheelUp || which == kWheelDown; };
    const control_hint::Key left = key(kTiltLeft), right = key(kTiltRight);
    if (wheel(code(kTiltLeft)) && wheel(code(kTiltRight))) c.turn = {L("Mouse wheel", "Mausrad"), 2};
    else if (!left.label.empty() && !right.label.empty()) c.turn = {left.label + "  " + right.label};
    if (c.pad && code(Wiimote::RemoteButton::Up) == SDL_GAMEPAD_BUTTON_DPAD_UP) {
        c.cross = {L("D-pad", "Steuerkreuz")};
    } else {
        for (const uint64_t way : {uint64_t{Wiimote::RemoteButton::Up}, uint64_t{Wiimote::RemoteButton::Left}, uint64_t{Wiimote::RemoteButton::Down}, uint64_t{Wiimote::RemoteButton::Right}}) {
            const std::string label = key(way).label;
            if (!label.empty()) c.cross.label += (c.cross.label.empty() ? "" : " ") + label;
        }
    }
    return c;
}

void DrawControlHints() {
    g_hintsShown = false;
    if (!g_ownHints || StartMenuOpen() || Wiimote::Slot(0).attached) return;
    const control_hint::State state = control_hint::Read();
    if (state.grip < 0) return;
    g_hintsShown = true;
    setup_menu::SetLanguage(SCGetLanguage_HLE());
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    ImVec2 picture = size;
    if (RuntimeConfigFile::ForceAspectEnabled()) { // black bars around the picture
        const float shown = aurora_get_present_aspect_ratio();
        const float aspect = shown > 0 ? shown : 16.0f / 9.0f;
        picture.x = std::min(picture.x, picture.y * aspect);
        picture.y = std::min(picture.y, picture.x / aspect);
    }
    const ImVec2 min{(size.x - picture.x) * 0.5f, (size.y - picture.y) * 0.5f};
    control_hint::Draw(ImGui::GetBackgroundDrawList(), min, {min.x + picture.x, min.y + picture.y}, state, HintControls(), ImGui::GetTime());
}

void DrawRemoteBindingRows(bool nunchuk) {
    const auto& actions = Wiimote::Bindings::Actions();
    for (int a = 0; a < static_cast<int>(actions.size()); ++a) {
        const auto& action = actions[static_cast<size_t>(a)];
        if (action.nunchuk != nunchuk) continue;
        std::array<std::string, Wiimote::Bindings::kSlotCount> names;
        for (int slot = 0; slot < Wiimote::Bindings::kSlotCount; ++slot) {
            const auto which = static_cast<Wiimote::Bindings::Slot>(slot);
            names[static_cast<size_t>(slot)] = KeyLabel(Wiimote::Bindings::Label(which, Wiimote::Bindings::Get(a, which)));
        }
        // A, 1 and HOME are printed on the remote and stay as they are.
        const char* label = std::string_view(action.label) == action.german ? action.label : L(action.label, action.german);
        if (const int slot = setup_menu::Keys(label, names); slot >= 0) {
            BeginRebind(slot == Wiimote::Bindings::kPad ? RebindKind::RemotePad : RebindKind::RemoteKey,
                        static_cast<uint16_t>(a * 4 + slot), label);
        }
    }
}

// Keys, mouse and gamepad for the virtual Wii Remote.
void DrawRemoteBindings() {
    using namespace Wiimote::Bindings;
    setup_menu::Section(L("Controls", "Steuerung"));
    int layout = CurrentLayout();
    const std::array layouts{L("Pull with A", "Ziehen mit A"), L("Move key", "Bewegungstaste"), L("My own", "Eigene")};
    if (setup_menu::Choice(L("Layout", "Vorlage"), &layout, std::span(layouts).first(HasOwn() ? 3 : 2))) {
        Choose(static_cast<Layout>(layout));
    }
    setup_menu::Help(layout == kMove ? L("Mouse: points, left A, right B. Hold the middle button or Ctrl: slowly tilts, quickly swings. Q/E turn, R/F tip, Shift shakes. Gamepad: right stick swings, with LT it tilts.",
                                         "Maus: zeigt, links A, rechts B. Mittlere Taste oder Strg halten: langsam neigen, schnell schwingen. Q/E drehen, R/F kippen, Umschalt sch\xC3\xBCttelt. Gamepad: rechter Stick schwingt, mit LT neigt er.")
                     : layout == kPull ? L("Mouse: points, left A, right B. Hold the left button and pull to swing. The wheel turns, E shakes. Gamepad: right stick swings, L3 with the left stick tilts.",
                                           "Maus: zeigt, links A, rechts B. Linke Taste halten und ziehen schwingt. Das Rad dreht, E sch\xC3\xBCttelt. Gamepad: rechter Stick schwingt, L3 mit dem linken Stick neigt.")
                                       : L("What you changed below. It is kept when you choose another layout.", "Was du unten ge\xC3\xA4ndert hast. Bleibt gespeichert, wenn du eine andere Vorlage w\xC3\xA4hlst."));
    if (layout != kOwn && HasOwn()) {
        setup_menu::Note(L("Changing the swing or a key replaces your own layout.", "Wer das Schwingen oder eine Taste \xC3\xA4ndert, ersetzt damit die gespeicherte eigene Belegung."));
    }
    int swing = SwingWithA() ? 0 : 1;
    if (setup_menu::Choice(L("Swinging with the mouse", "Schwingen mit der Maus"), &swing,
                           std::array{L("Hold A and pull", "A halten und ziehen"), L("Hold the tilt key", "Neige-Taste halten")})) {
        SetSwingWithA(swing == 0);
    }
    if (setup_menu::Toggle(L("Show these controls in the game", "Im Spiel diese Steuerung zeigen"), &g_ownHints)) {
        RuntimeConfigFile::SetRemoteSetting("hints", g_ownHints ? "controls" : "original");
    }
    setup_menu::Help(L("Instead of the pictures of a Wii Remote. A connected Wii Remote always brings back the original ones.",
                       "Statt der Bilder mit der Wii-Fernbedienung. Mit einer verbundenen Wii-Fernbedienung kommen immer die originalen."));
    setup_menu::Section(L("Keys, mouse and gamepad", "Tasten, Maus und Gamepad"));
    setup_menu::Note(L("Choose a field, then press what you want there. Left and middle: keyboard or mouse. Right: gamepad.",
                       "Ein Feld w\xC3\xA4hlen, dann dr\xC3\xBC" "cken, was dort hin soll. Links und Mitte: Tastatur oder Maus. Rechts: Gamepad."));
    DrawRemoteBindingRows(false);
    setup_menu::Section(L("Feel", "Gef\xC3\xBChl"));
    float pull = std::round(Wiimote::Bindings::PullDistance() * 100.0f);
    if (setup_menu::Slider(L("Pull for one swing", "Mausweg f\xC3\xBCr einen Schwung"), &pull, 10.0f, 150.0f, 5.0f, "%.0f%%")) {
        Wiimote::Bindings::SetPullDistance(pull / 100.0f);
    }
    setup_menu::Help(L("How far the mouse is pulled with the button held. 100% is half the height of the picture.",
                       "So weit wird die Maus mit gehaltener Taste gezogen. 100 % ist die halbe Bildh\xC3\xB6he."));
    float wheel = Wiimote::Bindings::WheelDegrees();
    if (setup_menu::Slider(L("Turn per wheel notch", "Drehung je Raste am Mausrad"), &wheel, 1.0f, 90.0f, 1.0f, "%.0f\xC2\xB0")) {
        Wiimote::Bindings::SetWheelDegrees(wheel);
    }
    DrawRumbleSettings();
}

void DrawNunchukBindings() {
    setup_menu::Section("Nunchuk");
    setup_menu::Note(L("The game never asks for a Nunchuk.", "Das Spiel fragt nie nach einem Nunchuk."));
    DrawRemoteBindingRows(true);
}

void DrawControllerSettings() {
    if (::GuestRegion::IsOtherGame(::GuestRegion::Current())) { // plays with Wii Remotes only
        if (const Wiimote::SlotInfo remote = Wiimote::Slot(0); remote.attached) DrawWiiRemoteDetails(0, remote);
        DrawRemoteBindings();
        DrawWiiRemoteSetup();
        DrawNunchukBindings();
        return;
    }
    ImGui::Dummy(ImVec2(Scaled(460.0f), 0.0f));
    for (uint32_t port = 0; port < PAD_MAX_CONTROLLERS; ++port) {
        DrawPlayerRow(port);
    }
    bool anyRemote = false;
    for (uint32_t player = 0; player < PAD_MAX_CONTROLLERS; ++player) {
        anyRemote |= Wiimote::Slot(player).attached;
    }
    if (PADCount() == 0 && !anyRemote) {
        ImGui::TextDisabled("No controller detected. Plug one in, or pair a Wii Remote below.");
    }

    const uint32_t port = static_cast<uint32_t>(g_controllerPort);
    ImGui::SeparatorText(("Player " + std::to_string(port + 1)).c_str());
    const Wiimote::SlotInfo remote = Wiimote::Slot(port);
    if (remote.attached) {
        DrawWiiRemoteDetails(port, remote);
        if (KeyboardActive(port) || PADGetIndexForPort(port) >= 0) {
            ImGui::Spacing();
        }
    }
    if (KeyboardActive(port)) {
        DrawKeyboardSettings(port);
    } else if (PADGetIndexForPort(port) < 0) {
        if (!remote.attached) {
            ImGui::TextDisabled("No device. Pick one in the list above.");
        }
    } else {
        ImGui::TextUnformatted("Ready to play.");
        DrawMotionTrickSettings(port);
        if (ImGui::CollapsingHeader("Customize buttons")) {
            ImGui::Indent();
            DrawGamepadMapping(port);
            if (ImGui::TreeNode("Advanced: Dolphin expressions")) {
                DrawExpressionSettings();
                ImGui::TreePop();
            }
            ImGui::Unindent();
        }
    }

    ImGui::Spacing();
    controller_mapping_wizard::DrawSetupList();
    DrawWiiRemoteSetup();
    DrawRumbleSettings();
}

void DrawAudioSettings() {
    const auto volume = [](const char* label, int& percent, auto apply) {
        if (setup_menu::Slider(label, &percent, 0, 100, 5, "%d%%")) apply(static_cast<float>(percent) / 100.0f);
    };
    setup_menu::Section(L("Volume", "Lautst\xC3\xA4rke"));
    volume(L("Everything", "Gesamt"), g_audioVolumePercent, [](float value) {
        AudioBackend::Instance().SetMasterVolume(value);
        RuntimeConfigFile::SetAudioVolume(value);
    });
    const bool kart = !::GuestRegion::IsOtherGame(::GuestRegion::Current()); // these act on the sound system of Mario Kart
    if (kart) {
        volume("Music", g_musicVolumePercent, [](float value) { MusicAttenuation::SetMusicVolume(value); RuntimeConfigFile::SetMusicVolume(value); });
        volume("Sound effects", g_soundEffectsVolumePercent, [](float value) { MusicAttenuation::SetSoundEffectsVolume(value); RuntimeConfigFile::SetSoundEffectsVolume(value); });
        volume("UI", g_uiVolumePercent, [](float value) { MusicAttenuation::SetUiVolume(value); RuntimeConfigFile::SetUiVolume(value); });
        volume("Voices", g_voicesVolumePercent, [](float value) { MusicAttenuation::SetVoicesVolume(value); RuntimeConfigFile::SetVoicesVolume(value); });
    }
    if (setup_menu::Toggle(L("Mute", "Stumm"), &g_audioMuted)) {
        AudioBackend::Instance().SetMuted(g_audioMuted);
        RuntimeConfigFile::SetAudioMuted(g_audioMuted);
    }
    if (const char* label = L("Key for mute", "Taste f\xC3\xBCr Stumm"); setup_menu::Button(label, KeyLabel(KeyBindingName(g_muteHotkey)).c_str())) {
        BeginRebind(RebindKind::MuteHotkey, 0, label);
    }
    setup_menu::Section(L("Sounds of the Wii Remote", "T\xC3\xB6ne der Fernbedienung"));
    int always = RuntimeConfigFile::RemoteOnPc() ? 1 : 0;
    if (setup_menu::Choice(L("Where they are heard", "Wo sie zu h\xC3\xB6ren sind"), &always,
                           std::array{L("Automatic", "Automatisch"), L("Always PC speakers", "Immer PC-Lautsprecher")})) {
        Wiimote::TheRemoteSpeaker().SetAlwaysPc(always == 1);
        RuntimeConfigFile::SetRemoteOnPc(always == 1);
    }
    setup_menu::Help(L("Automatic: from the Wii Remote when a real one is connected, otherwise from the PC speakers.",
                       "Automatisch: aus der Fernbedienung, wenn eine echte verbunden ist, sonst aus den PC-Lautsprechern."));
    volume(L("Their volume on the PC", "Lautst\xC3\xA4rke am PC"), g_remoteVolumePercent, [](float value) {
        Wiimote::TheRemoteSpeaker().SetVolume(value);
        RuntimeConfigFile::SetRemoteVolume(value);
    });
    setup_menu::Help(L("A real Wii Remote has its own volume in the HOME menu.", "Eine echte Fernbedienung hat ihre eigene Lautst\xC3\xA4rke im HOME-Men\xC3\xBC."));
    setup_menu::Section(L("Extras", "Weiteres"));
    if (setup_menu::Toggle(L("Mix sound on its own thread", "Ton in eigenem Thread mischen"), &g_audioMixWorker)) {
        // Applies immediately: SetMixWorkerEnabled joins any in-flight mix
        // before switching, so the change never lands mid-frame.
        AxDspHle::SetMixWorkerEnabled(g_audioMixWorker);
        RuntimeConfigFile::SetAudioMixWorker(g_audioMixWorker);
    }
    setup_menu::Help(L("Faster. Turn it off if the sound has problems.", "Schneller. Bei Tonproblemen ausschalten."));
    if (kart) {
        if (setup_menu::Toggle("Mute music while other media plays", &g_attenuateMusicWhenMediaPlays)) {
            MusicAttenuation::SetEnabled(g_attenuateMusicWhenMediaPlays);
            RuntimeConfigFile::SetAttenuateMusicWhenMediaPlays(g_attenuateMusicWhenMediaPlays);
        }
        if (g_attenuateMusicWhenMediaPlays && MusicAttenuation::IsMediaControlInitializationComplete() && !MusicAttenuation::IsMediaControlAvailable()) {
            setup_menu::Note("Media controls are unavailable.");
        }
    }
}

void ApplyPictureFilter() { present_filter::Set({g_smaa, g_fsr1, g_sharpness}); }

void DrawResolutionSetting() {
    std::array<const char*, kResolutions.size()> names{};
    int count = 0, current = -1; // the highest ones come last and do not go with many frames per second
    for (const auto& resolution : kResolutions) {
        if (IsHighFrameRateMode() && IsHighResolutionScale(resolution.scale)) continue;
        if (std::fabs(resolution.scale - g_resolutionScale) < 0.001f) current = count;
        names[static_cast<size_t>(count++)] = L(resolution.label, resolution.german);
    }
    if (setup_menu::Choice(L("Resolution", "Aufl\xC3\xB6sung"), &current, std::span(names).first(static_cast<size_t>(count)))) {
        SetResolutionScale(kResolutions[static_cast<size_t>(current)].scale);
    }
    setup_menu::Help(L("Automatic draws as many pixels as the window has.", "Automatisch zeichnet so viele Bildpunkte, wie das Fenster hat."));
}

void DrawGraphicsSettings() {
    setup_menu::Section(L("Screen", "Bildschirm"));
    const int before = g_displayMode;
    if (setup_menu::Choice(L("Display", "Anzeige"), &g_displayMode,
                           std::array{L("Window", "Fenster"), L("Full screen", "Vollbild"), L("Exclusive full screen", "Exklusives Vollbild")})) {
        const int wanted = g_displayMode;
        if (!g_startMenu.load(std::memory_order_acquire)) ApplyDisplayMode();
        if (g_displayMode == wanted) {
            RuntimeConfigFile::SetDisplayMode(std::string(kDisplayModeConfigNames[static_cast<size_t>(wanted)]));
        } else if (wanted == AURORA_DISPLAY_MODE_EXCLUSIVE && before == AURORA_DISPLAY_MODE_BORDERLESS) {
            // Not every system has it: go on to the next one instead of never getting past it.
            g_displayMode = AURORA_DISPLAY_MODE_WINDOWED;
            ApplyDisplayMode();
            RuntimeConfigFile::SetDisplayMode(std::string(kDisplayModeConfigNames[AURORA_DISPLAY_MODE_WINDOWED]));
        }
    }
    setup_menu::Help(g_startMenu.load(std::memory_order_acquire)
                         ? L("The menu stays in a window, this applies when the game starts.", "Das Men\xC3\xBC bleibt im Fenster, das gilt ab dem Spielstart.")
                         : L("Alt+Enter switches at any time.", "Alt+Enter wechselt jederzeit."));
    int shape = !g_widescreen ? 2 : g_forceAspect ? 0 : 1;
    if (setup_menu::Choice(L("Shape of the picture", "Bildformat"), &shape,
                           std::array{L("16:9", "16:9"), L("Fill the window", "Fenster f\xC3\xBCllen"), L("4:3", "4:3")})) {
        g_widescreen = shape != 2;
        g_forceAspect = shape != 1;
        RuntimeConfigFile::SetWidescreen(g_widescreen);
        SetMkwForceAspect(g_forceAspect);
        RuntimeConfigFile::SetForceAspect(g_forceAspect);
    }
    setup_menu::Help(L("On other screens 16:9 and 4:3 keep black bars, filling the window stretches the picture. 4:3 needs a restart of the game.",
                       "16:9 und 4:3 lassen auf anderen Bildschirmen schwarze R\xC3\xA4nder, F\xC3\xBCllen verzerrt das Bild. 4:3 gilt erst nach einem Neustart des Spiels."));
    if (setup_menu::Toggle("VSync", &g_vsync)) {
        aurora_enable_vsync(g_vsync);
        RuntimeConfigFile::SetVsync(g_vsync);
    }
    setup_menu::Help(L("Without it the picture can tear.", "Ohne kann das Bild zerrei\xC3\x9F" "en."));

    setup_menu::Section(L("Quality", "Bildqualit\xC3\xA4t"));
    DrawResolutionSetting();
    if (setup_menu::Toggle(L("Smooth edges (SMAA)", "Kantengl\xC3\xA4ttung (SMAA)"), &g_smaa)) {
        RuntimeConfigFile::SetSmaa(g_smaa);
        ApplyPictureFilter();
    }
    if (setup_menu::Toggle(L("FSR 1 upscaling", "Hochskalieren mit FSR 1"), &g_fsr1)) {
        RuntimeConfigFile::SetFsr1(g_fsr1);
        ApplyPictureFilter();
    }
    setup_menu::Help(L("Only acts while the resolution is lower than the window. Good for weaker graphics cards.",
                       "Wirkt nur, wenn die Aufl\xC3\xB6sung kleiner als das Fenster ist. Gut f\xC3\xBCr schw\xC3\xA4" "chere Grafikkarten."));
    float sharpness = std::round(g_sharpness * 100.0f);
    if (setup_menu::Slider(L("Sharpening", "Sch\xC3\xA4rfe"), &sharpness, 0.0f, 100.0f, 5.0f, "%.0f%%")) {
        g_sharpness = sharpness / 100.0f;
        ApplyPictureFilter();
        RuntimeConfigFile::SetSharpness(g_sharpness);
    }
    if (setup_menu::Toggle(L("Sharper than on the Wii", "Sch\xC3\xA4rfer als auf der Wii"), &g_disableCopyFilter)) {
        GX_SYNC_INLINE();
        aurora_set_disable_copy_filter(g_disableCopyFilter);
        RuntimeConfigFile::SetDisableCopyFilter(g_disableCopyFilter);
    }
    setup_menu::Help(L("Leaves out the soft filter the Wii puts over the picture.", "L\xC3\xA4sst den Weichzeichner weg, den die Wii \xC3\xBC" "ber das Bild legt."));

    setup_menu::Section(L("Smoothness", "Fl\xC3\xBCssigkeit"));
    if (setup_menu::Choice(L("Pictures per second", "Bilder pro Sekunde"), &g_pictureFpsChoice,
                           std::array{L("Like the screen", "Wie der Bildschirm"), L("Original (30)", "Original (30)"), "60 FPS",
                                      "120 FPS", "180 FPS", "240 FPS", "300 FPS", "360 FPS"})) {
        ApplyPictureFps();
        RuntimeConfigFile::SetPictureFps(kPictureFps[static_cast<size_t>(g_pictureFpsChoice)]);
        LimitResolutionForFrameRate();
        if (aurora_get_display_mode() == AURORA_DISPLAY_MODE_EXCLUSIVE) {
            // Re-apply exclusive mode so the display refresh tracks the new target.
            aurora_set_display_mode(AURORA_DISPLAY_MODE_EXCLUSIVE);
        }
    }
    setup_menu::Help(L("The game always calculates 30 pictures per second in the stages. The pictures in between are added, the speed stays the same.",
                       "Das Spiel rechnet in den Stufen immer 30 Bilder pro Sekunde. Die Bilder dazwischen kommen dazu, das Tempo bleibt gleich."));
    if (setup_menu::Toggle(L("Do not wait for shaders", "Nicht auf Shader warten"), &g_skipUnreadyPipelines)) {
        GX_SYNC_INLINE();
        aurora_set_skip_unready_pipelines(g_skipUnreadyPipelines);
        RuntimeConfigFile::SetSkipUnreadyPipelines(g_skipUnreadyPipelines);
    }
    setup_menu::Help(L("No stutter, but new things may show up a moment late.", "Kein Ruckeln, daf\xC3\xBCr erscheint Neues manchmal einen Augenblick sp\xC3\xA4ter."));
    if (setup_menu::Toggle(L("Faster input", "Schnellere Eingabe"), &g_lateTickStart)) {
        VI_HLE_SetLateTickStart(g_lateTickStart);
        RuntimeConfigFile::SetLateTickStart(g_lateTickStart);
    }
    setup_menu::Help(L("Reads the input about 10 ms later, just before the frame. Turn it off if the game stutters.",
                       "Liest die Eingabe etwa 10 ms sp\xC3\xA4ter, kurz vor dem Bild. Bei Ruckeln ausschalten."));
    // The debug overlay builds on the FPS readout, so it holds the switch on without
    // touching the saved show_fps value.
    bool showFps = g_showFps || g_debugOverlay;
    if (setup_menu::Toggle(L("Show FPS", "FPS anzeigen"), &showFps) && !g_debugOverlay) {
        g_showFps = showFps;
        RuntimeConfigFile::SetShowFps(g_showFps);
    }
    if (!::GuestRegion::IsOtherGame(::GuestRegion::Current())) { // the bloom of Mario Kart
        constexpr uint32_t kBloom = 0x10u;
        bool disabled = (g_disabledPostProcessingPaths & kBloom) != 0;
        if (setup_menu::Toggle("Disable bloom", &disabled)) {
            g_disabledPostProcessingPaths ^= kBloom;
            RuntimeGameGraphicsOptions::SetDisabledPostProcessingPaths(g_disabledPostProcessingPaths);
            RuntimeConfigFile::SetDisabledPostProcessingPaths(g_disabledPostProcessingPaths);
        }
    }
#if defined(__APPLE__)
    if (aurora_is_metalfx_spatial_supported() && setup_menu::Toggle("MetalFX", &g_metalFxSpatialUpscaling)) {
        aurora_set_metalfx_spatial(g_metalFxSpatialUpscaling);
        RuntimeConfigFile::SetMetalFxSpatialUpscaling(g_metalFxSpatialUpscaling);
    }
#endif
    if (g_debugOptions) {
        if (setup_menu::Toggle("Advanced debug overlay", &g_debugOverlay)) {
            PerfStats::SetOverlayEnabled(g_debugOverlay);
            RuntimeConfigFile::SetDebugOverlay(g_debugOverlay);
        }
#if defined(_WIN32)
        // The display vblank grid comes from DWM; elsewhere the option would do nothing.
        if (setup_menu::Toggle("Pace presents on display vblanks", &g_vblankPacedPresents)) {
            aurora_set_vblank_paced_presents(g_vblankPacedPresents);
            RuntimeConfigFile::SetVblankPacedPresents(g_vblankPacedPresents);
        }
#endif
    }
    setup_menu::Info(L("Graphics interface", "Grafikschnittstelle"), GraphicsApiDisplayName());
}

namespace debug_overlay {

constexpr float kGraphWindowMs = 2000.0f;
constexpr float kGameFrameMs = 1000.0f / 60.0f;
constexpr ImVec2 kGraphSize{420.0f, 90.0f};
constexpr ImU32 kNativeColor = IM_COL32(235, 235, 235, 255);
constexpr ImU32 kInterpolatedColor = IM_COL32(90, 200, 120, 255);
constexpr ImU32 kMissedColor = IM_COL32(255, 80, 80, 255);
constexpr ImU32 kLateColor = IM_COL32(255, 220, 60, 255);
// A present this far past its scheduled slot is visibly mistimed.
constexpr float kLatePresentMs = 1.0f;
constexpr ImU32 kBusyColor = IM_COL32(255, 170, 60, 220);
constexpr ImU32 kWaitColor = IM_COL32(110, 160, 255, 200);
constexpr ImVec4 kHeaderColor{0.55f, 0.8f, 1.0f, 1.0f};
constexpr ImVec4 kWarnColor{1.0f, 0.75f, 0.25f, 1.0f};

struct StepSample {
    float ms = 0.0f;     // duration, also the plotted height
    float overlay = -1;  // optional second series (negative: none)
    ImU32 color = kNativeColor;
};

// Time-axis step plot: every sample is as wide as it lasted, so a hitch reads as a wide, tall
// step and graphs sharing kGraphWindowMs line up in time. Newest sample is at the right edge.
void DrawStepGraph(const char* id, const StepSample* samples, size_t count, float yMaxMs,
                   std::initializer_list<std::pair<float, const char*>> references, ImU32 overlayColor) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 end{origin.x + kGraphSize.x, origin.y + kGraphSize.y};
    ImGui::Dummy(kGraphSize);
    ImGui::PushID(id);
    draw->AddRectFilled(origin, end, IM_COL32(0, 0, 0, 110));
    const auto yOf = [&](float ms) {
        return end.y - std::clamp(ms / yMaxMs, 0.0f, 1.0f) * kGraphSize.y;
    };
    for (const auto& [ms, label] : references) {
        if (ms <= 0.0f || ms > yMaxMs) {
            continue;
        }
        const float y = yOf(ms);
        draw->AddLine(ImVec2(origin.x, y), ImVec2(end.x, y), IM_COL32(255, 255, 255, 60));
        draw->AddText(ImVec2(origin.x + 2.0f, y - ImGui::GetTextLineHeight()), IM_COL32(255, 255, 255, 120), label);
    }
    char top[32];
    std::snprintf(top, sizeof(top), "%.0f ms", yMaxMs);
    draw->AddText(ImVec2(end.x - ImGui::CalcTextSize(top).x - 2.0f, origin.y), IM_COL32(255, 255, 255, 120), top);

    const float pixelsPerMs = kGraphSize.x / kGraphWindowMs;
    float right = end.x;
    float previousY = -1.0f;
    float previousOverlayY = -1.0f;
    for (size_t i = count; i-- > 0 && right > origin.x;) {
        const StepSample& sample = samples[i];
        const float left = std::max(origin.x, right - sample.ms * pixelsPerMs);
        const float y = yOf(sample.ms);
        draw->AddLine(ImVec2(left, y), ImVec2(right, y), sample.color, 1.5f);
        if (previousY >= 0.0f) {
            draw->AddLine(ImVec2(right, y), ImVec2(right, previousY), sample.color, 1.0f);
        }
        previousY = y;
        if (sample.overlay >= 0.0f) {
            const float overlayY = yOf(sample.overlay);
            draw->AddLine(ImVec2(left, overlayY), ImVec2(right, overlayY), overlayColor, 1.0f);
            if (previousOverlayY >= 0.0f) {
                draw->AddLine(ImVec2(right, overlayY), ImVec2(right, previousOverlayY), overlayColor, 1.0f);
            }
            previousOverlayY = overlayY;
        }
        right = left;
    }
    ImGui::PopID();
}

// Events per second over the time the counted samples actually cover; a long hitch can make that
// more than the nominal one-second window.
float PerSecond(size_t count, float coveredMs) {
    return coveredMs > 0.0f ? static_cast<float>(count) * 1000.0f / coveredMs : 0.0f;
}

// Y range that keeps the expected frame time in the lower half and still shows spikes.
float GraphRange(float expectedMs, float worstMs) {
    float range = std::max(expectedMs * 2.0f, 8.0f);
    while (range < worstMs && range < 100.0f) {
        range *= 2.0f;
    }
    return range;
}

struct WindowStats {
    float fps = 0.0f;
    float onePercentLowFps = 0.0f;
    float worstMs = 0.0f;
    size_t count = 0;
};

// Stats over the newest samples covering `windowMs`.
template <typename T, typename F>
WindowStats ComputeStats(const T* samples, size_t count, float windowMs, F&& durationOf) {
    WindowStats stats;
    std::vector<float> durations;
    float total = 0.0f;
    for (size_t i = count; i-- > 0 && total < windowMs;) {
        const float ms = durationOf(samples[i]);
        if (ms <= 0.0f) {
            continue;
        }
        durations.push_back(ms);
        total += ms;
    }
    if (durations.empty() || total <= 0.0f) {
        return stats;
    }
    stats.count = durations.size();
    stats.fps = 1000.0f * static_cast<float>(durations.size()) / total;
    const size_t p99 = std::min(durations.size() - 1, durations.size() * 99 / 100);
    std::nth_element(durations.begin(), durations.begin() + static_cast<ptrdiff_t>(p99), durations.end());
    stats.onePercentLowFps = durations[p99] > 0.0f ? 1000.0f / durations[p99] : 0.0f;
    stats.worstMs = *std::max_element(durations.begin(), durations.end());
    return stats;
}

// Interpolation counters are cumulative; the overlay shows them as per-second rates.
struct InterpolationRates {
    Clock::time_point sampledAt{};
    AuroraFrameInterpolationDiagnostics last{};
    uint64_t lastSkippedSlots = 0;
    float sealedPerSecond = 0.0f;
    float lowMatchPercent = 0.0f;
    float replayUnsafePercent = 0.0f;
    float slotReductionsPerSecond = 0.0f;
    float lateSealDropsPerSecond = 0.0f;
    float skippedSlotsPerSecond = 0.0f;
};
InterpolationRates g_interpolationRates;

std::array<float, PerfStats::kFrameHistorySize> g_matchHistory{};
size_t g_matchHistoryWrite = 0;
uint64_t g_matchSampledFrame = UINT64_MAX;

void UpdateInterpolationRates(const AuroraFrameInterpolationDiagnostics& now) {
    InterpolationRates& rates = g_interpolationRates;
    const auto time = Clock::now();
    const uint64_t skipped = aurora_get_skipped_interpolation_slots();
    if (rates.sampledAt == Clock::time_point{} || now.framesSealed < rates.last.framesSealed) {
        rates.sampledAt = time;
        rates.last = now;
        rates.lastSkippedSlots = skipped;
        return;
    }
    const float seconds = std::chrono::duration<float>(time - rates.sampledAt).count();
    if (seconds < 1.0f) {
        return;
    }
    const auto delta = [](uint64_t current, uint64_t previous) {
        return static_cast<float>(current >= previous ? current - previous : 0);
    };
    const float sealed = delta(now.framesSealed, rates.last.framesSealed);
    rates.sealedPerSecond = sealed / seconds;
    rates.lowMatchPercent = sealed > 0 ? 100.0f * delta(now.framesLowMatch, rates.last.framesLowMatch) / sealed : 0;
    rates.replayUnsafePercent =
        sealed > 0 ? 100.0f * delta(now.framesReplayUnsafe, rates.last.framesReplayUnsafe) / sealed : 0;
    rates.slotReductionsPerSecond = delta(now.slotReductions, rates.last.slotReductions) / seconds;
    rates.lateSealDropsPerSecond = delta(now.lateSealDrops, rates.last.lateSealDrops) / seconds;
    rates.skippedSlotsPerSecond = delta(skipped, rates.lastSkippedSlots) / seconds;
    rates.sampledAt = time;
    rates.last = now;
    rates.lastSkippedSlots = skipped;
}

void SectionHeader(const char* text) {
    ImGui::Spacing();
    ImGui::TextColored(kHeaderColor, "%s", text);
}

void Legend(ImU32 color, const char* label) {
    ImGui::SameLine();
    ImGui::ColorButton(label, ImGui::ColorConvertU32ToFloat4(color),
                       ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoBorder,
                       ImVec2(ImGui::GetTextLineHeight() * 0.6f, ImGui::GetTextLineHeight() * 0.6f));
    ImGui::SameLine(0.0f, 3.0f);
    ImGui::TextDisabled("%s", label);
}

void DrawPresentSection(uint32_t targetFps) {
    static std::array<AuroraPresentSample, 1024> history{};
    const uint32_t count = aurora_get_present_history(history.data(), static_cast<uint32_t>(history.size()));
    const WindowStats stats =
        ComputeStats(history.data(), count, 1000.0f, [](const AuroraPresentSample& s) { return s.intervalMs; });

    std::vector<StepSample> steps;
    steps.reserve(count);
    float interpolatedMs = 0.0f;
    float totalMs = 0.0f;
    float waitTotal = 0.0f;
    float waitWorst = 0.0f;
    size_t waitCount = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const auto& sample = history[i];
        if (sample.intervalMs <= 0.0f) {
            continue;
        }
        steps.push_back({.ms = sample.intervalMs,
                         .overlay = sample.waitMs,
                         .color = sample.lateMs > kLatePresentMs ? kLateColor
                                  : sample.interpolated          ? kInterpolatedColor
                                                                 : kNativeColor});
    }
    float covered = 0.0f;
    size_t latePresents = 0;
    for (uint32_t i = count; i-- > 0 && covered < 1000.0f;) {
        const auto& sample = history[i];
        covered += sample.intervalMs;
        totalMs += sample.intervalMs;
        if (sample.interpolated) {
            interpolatedMs += sample.intervalMs;
        }
        waitTotal += sample.waitMs;
        waitWorst = std::max(waitWorst, sample.waitMs);
        latePresents += sample.lateMs > kLatePresentMs ? 1 : 0;
        ++waitCount;
    }

    SectionHeader("Presented frames (every frame sent to the display)");
    if (stats.count == 0) {
        ImGui::TextDisabled("No presents yet");
        return;
    }
    ImGui::Text("%.1f fps   1%% low %.1f   worst %.2f ms", stats.fps, stats.onePercentLowFps, stats.worstMs);
    ImGui::Text("interpolated %.0f%% of screen time   present wait avg %.2f / max %.2f ms",
                totalMs > 0 ? 100.0f * interpolatedMs / totalMs : 0.0f,
                waitCount ? waitTotal / static_cast<float>(waitCount) : 0.0f, waitWorst);
    if (latePresents > 0) {
        ImGui::TextColored(kWarnColor, "late presents %.1f/s: shown more than %.0f ms after their slot",
                           PerSecond(latePresents, covered), kLatePresentMs);
    }
    const float expectedMs = targetFps > 60 ? 1000.0f / static_cast<float>(targetFps) : kGameFrameMs;
    char targetLabel[32];
    std::snprintf(targetLabel, sizeof(targetLabel), "%u fps", targetFps > 60 ? targetFps : 60u);
    DrawStepGraph("presents", steps.data(), steps.size(), GraphRange(expectedMs, stats.worstMs),
                  {{expectedMs, targetLabel}, {kGameFrameMs, "60 fps"}}, kWaitColor);
    ImGui::TextDisabled("Legend:");
    Legend(kNativeColor, "native");
    Legend(kInterpolatedColor, "interpolated");
    Legend(kLateColor, "late");
    Legend(kWaitColor, "present wait");
}

void DrawGameFrameSection() {
    std::array<PerfStats::FrameSample, PerfStats::kFrameHistorySize> history{};
    const size_t count = PerfStats::CopyFrameHistory(history.data(), history.size());
    SectionHeader("Game frames (60 Hz simulation + GX)");
    if (count == 0) {
        ImGui::TextDisabled("Collecting...");
        return;
    }
    const WindowStats stats = ComputeStats(history.data(), count, 1000.0f,
                                           [](const PerfStats::FrameSample& s) { return s.intervalMs; });
    std::vector<StepSample> steps;
    steps.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        steps.push_back({.ms = history[i].intervalMs,
                         .overlay = history[i].busyMs,
                         .color = history[i].missedRetrace ? kMissedColor : kNativeColor});
    }
    float busyTotal = 0.0f;
    float busyWorst = 0.0f;
    size_t busyCount = 0;
    size_t missed = 0;
    float covered = 0.0f;
    for (size_t i = count; i-- > 0 && covered < 1000.0f;) {
        covered += history[i].intervalMs;
        busyTotal += history[i].busyMs;
        busyWorst = std::max(busyWorst, history[i].busyMs);
        missed += history[i].missedRetrace ? 1 : 0;
        ++busyCount;
    }
    const float busyAverage = busyCount ? busyTotal / static_cast<float>(busyCount) : 0.0f;
    ImGui::Text("%.1f fps   1%% low %.1f   worst %.2f ms", stats.fps, stats.onePercentLowFps, stats.worstMs);
    if (missed > 0) {
        ImGui::TextColored(kWarnColor, "missed vblank %.1f/s: those frames lose their interpolated slots",
                           PerSecond(missed, covered));
    }
    ImGui::Text("game thread busy avg %.2f / max %.2f ms (budget %.2f ms, %.0f%% used)", busyAverage, busyWorst,
                kGameFrameMs, 100.0f * busyAverage / kGameFrameMs);
    DrawStepGraph("game", steps.data(), steps.size(), GraphRange(kGameFrameMs, stats.worstMs),
                  {{kGameFrameMs, "16.7 ms"}}, kBusyColor);
    ImGui::TextDisabled("Legend:");
    Legend(kNativeColor, "frame time");
    Legend(kMissedColor, "missed vblank");
    Legend(kBusyColor, "game thread busy");
}

void DrawInterpolationSection(uint32_t targetFps) {
    SectionHeader("Frame interpolation");
    AuroraFrameInterpolationDiagnostics diagnostics{};
    aurora_get_frame_interpolation_diagnostics(&diagnostics);
    UpdateInterpolationRates(diagnostics);
    if (targetFps <= 60 || diagnostics.targetFps == 0) {
        ImGui::TextDisabled("Off");
        return;
    }
    const float matchPercent =
        diagnostics.matchable ? 100.0f * static_cast<float>(diagnostics.matches) / diagnostics.matchable : 100.0f;
    if (g_matchSampledFrame != g_presentedFrame) {
        g_matchSampledFrame = g_presentedFrame;
        g_matchHistory[g_matchHistoryWrite] = matchPercent;
        g_matchHistoryWrite = (g_matchHistoryWrite + 1) % g_matchHistory.size();
    }
    const auto& rates = g_interpolationRates;
    ImGui::Text("target %u fps   slots %u/%u   %s%s", diagnostics.targetFps, diagnostics.activeSamples,
                diagnostics.targetSamples, diagnostics.eligible ? "active" : "inactive",
                diagnostics.replaySafe ? "" : ", replay unsafe");
    ImGui::Text("draws matched %.0f%% (%u/%u, %u candidates)", matchPercent, diagnostics.matches,
                diagnostics.matchable, diagnostics.candidates);
    // Matched but rejected by the motion gate: these repeat the end pose in every slot, which looks
    // like duplicated frames while every timing number stays healthy.
    ImGui::TextColored(diagnostics.frozen > 0 ? kWarnColor : ImGui::GetStyleColorVec4(ImGuiCol_Text),
                       "frozen transforms %u (moved %u, turned %u, bad %u)   camera-arc %u", diagnostics.frozen,
                       diagnostics.frozenMoved, diagnostics.frozenTurned,
                       diagnostics.frozen - std::min(diagnostics.frozen, diagnostics.frozenMoved + diagnostics.frozenTurned),
                       diagnostics.rotationCompensated);
    const ImVec4 lowColor = rates.lowMatchPercent > 10.0f ? kWarnColor : ImGui::GetStyleColorVec4(ImGuiCol_Text);
    ImGui::TextColored(lowColor, "low-match frames %.0f%%   replay-unsafe frames %.0f%%", rates.lowMatchPercent,
                       rates.replayUnsafePercent);
    const bool dropping =
        rates.skippedSlotsPerSecond > 0.5f || rates.lateSealDropsPerSecond > 0.5f || rates.slotReductionsPerSecond > 0.5f;
    ImGui::TextColored(dropping ? kWarnColor : ImGui::GetStyleColorVec4(ImGuiCol_Text),
                       "slots dropped %.0f/s   late seals %.0f/s   slot reductions %.0f/s", rates.skippedSlotsPerSecond,
                       rates.lateSealDropsPerSecond, rates.slotReductionsPerSecond);
    // Unmatched draws render their end-frame pose in every slot: low match means parts of the
    // scene move at 60 Hz even though presents run at the target rate.
    std::array<float, PerfStats::kFrameHistorySize> ordered{};
    for (size_t i = 0; i < ordered.size(); ++i) {
        ordered[i] = g_matchHistory[(g_matchHistoryWrite + i) % g_matchHistory.size()];
    }
    ImGui::PlotLines("##match", ordered.data(), static_cast<int>(ordered.size()), 0, "draws matched % (per game frame)",
                     0.0f, 100.0f, ImVec2(kGraphSize.x, 45.0f));
}

void DrawRendererSection(double refreshRate, bool vsync) {
    SectionHeader("Renderer");
    const AuroraStats* stats = aurora_get_stats();
    ImGui::Text("%s   display %.0f Hz   VSync %s", GraphicsApiDisplayName(), refreshRate, vsync ? "on" : "off");
    if (stats != nullptr) {
        ImGui::Text("%u draws (%u merged)   %u pipelines   %u compiling", stats->drawCallCount,
                    stats->mergedDrawCallCount, stats->createdPipelines, stats->queuedPipelines);
        ImGui::Text("upload/frame: vtx %.1f KB  idx %.1f KB  uni %.1f KB  tex %.1f KB", stats->lastVertSize / 1024.0f,
                    stats->lastIndexSize / 1024.0f, stats->lastUniformSize / 1024.0f,
                    stats->lastTextureUploadSize / 1024.0f);
    }
}

} // namespace debug_overlay

void DrawFpsOverlay(float menuHeight) {
    AuroraPresentTiming presentTiming{};
    aurora_get_present_timing(&presentTiming);
    if (g_presentedFrame % 64 == 0) ApplyPictureFps();
    const uint32_t targetFps = PictureFps();
    const double refreshRate = aurora_get_display_refresh_rate();
    const bool interpolationInactive = targetFps > 60 && !aurora_display_shows_interpolation();
    static PacingWarning warning;
    const bool unevenPacing = !StartupScreenVisible() &&
        warning.Visible(targetFps, refreshRate, g_vsync, interpolationInactive, Clock::now());
    PerfStats::SetOverlayEnabled(g_debugOverlay);
    const bool showFps = g_showFps || g_debugOverlay;
    if (!showFps && !unevenPacing && !interpolationInactive) {
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    constexpr float kMargin = 10.0f;
    const float top = menuHeight + kMargin;
    // The hint about the controls lies in the right corner.
    ImGui::SetNextWindowPos(ImVec2(g_hintsShown ? kMargin : io.DisplaySize.x - kMargin, top), ImGuiCond_Always, ImVec2(g_hintsShown ? 0.0f : 1.0f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.55f);
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_AlwaysAutoResize |
                                         ImGuiWindowFlags_NoDecoration |
                                         ImGuiWindowFlags_NoFocusOnAppearing |
                                         ImGuiWindowFlags_NoInputs |
                                         ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoNav |
                                         ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("FPS Overlay", nullptr, kFlags)) {
        if (showFps && presentTiming.sampleCount == 0) {
            ImGui::TextUnformatted("FPS: --");
        } else if (showFps) {
            // Present timing includes the additional frames produced by
            // interpolation, so this remains the actual displayed FPS.
            ImGui::Text("FPS: %.1f", presentTiming.framesPerSecond);
            // Replay-unsafe frames hold the presented cadence with duplicated
            // slots, so the counter alone reads 180 while the motion on screen
            // is 60 Hz. Surface the divergence instead of hiding it.
            if (presentTiming.effectiveFramesPerSecond <
                presentTiming.framesPerSecond * 0.95) {
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f), "Motion: %.1f",
                                   presentTiming.effectiveFramesPerSecond);
            }
        }
        if (interpolationInactive) {
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                               "%u FPS interpolation has no effect on a %.0f Hz display.", targetFps,
                               refreshRate);
        }
        if (unevenPacing) {
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                               "%u FPS interpolation on a %.0f Hz display without VSync is not smooth.\n"
                               "Enable VSync for smooth motion.",
                               targetFps, refreshRate);
        }
        if (g_debugOverlay) {
            ImGui::SetWindowFontScale(0.9f);
            debug_overlay::DrawPresentSection(targetFps);
            debug_overlay::DrawGameFrameSection();
            debug_overlay::DrawInterpolationSection(targetFps);
            debug_overlay::DrawRendererSection(refreshRate, g_vsync);
            ImGui::SetWindowFontScale(1.0f);
        }
    }
    ImGui::End();
}

void DrawShaderCompilationStatus(float menuHeight) {
    const uint32_t queuedPipelines = aurora_get_queued_pipeline_count();
    if (queuedPipelines == 0 || !g_skipUnreadyPipelines) { // when drawing waits for them, nothing is missing
        return;
    }

    constexpr float kMargin = 10.0f;
    const float top = menuHeight + kMargin;
    ImGui::SetNextWindowPos(ImVec2(kMargin, top), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.55f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(7.0f, 4.0f));
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_AlwaysAutoResize |
                                        ImGuiWindowFlags_NoDecoration |
                                        ImGuiWindowFlags_NoFocusOnAppearing |
                                        ImGuiWindowFlags_NoInputs |
                                        ImGuiWindowFlags_NoMove |
                                        ImGuiWindowFlags_NoNav |
                                        ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("Shader Compilation Status", nullptr, kFlags)) {
        ImGui::SetWindowFontScale(0.85f);
        ImGui::Text("%u shader%s compiling", queuedPipelines, queuedPipelines == 1 ? "" : "s");
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

setup_menu::Progress ShaderProgress() {
    if (!g_bootShaderNotice || g_bootShadersReady.load(std::memory_order_relaxed)) return {};
    return {g_bootShaderTotal - std::min(g_bootShaderTotal, aurora_get_queued_pipeline_count()), g_bootShaderTotal};
}

void DrawStartupScreen() {
    if (!StartupScreenVisible() || g_topBarVisible) {
        return;
    }

    setup_menu::SetLanguage(SCGetLanguage_HLE()); // the menu may never have been open
    setup_menu::DrawStartScreen(ShaderProgress());
}

void UpdateBootShaderState() {
    if (g_bootShadersReady.load(std::memory_order_relaxed)) {
        return;
    }
    const auto now = Clock::now();
    if (g_bootShaderWaitStart == Clock::time_point{}) {
        g_bootShaderWaitStart = now;
    }
    const uint32_t queued = aurora_get_queued_pipeline_count();
    g_bootShaderNotice |= queued > kBootShaderNoticeThreshold;
    g_bootShaderTotal = std::max(g_bootShaderTotal, queued);
    if (queued == 0 || now - g_bootShaderWaitStart > kBootShaderWaitLimit) {
        g_bootShadersReady.store(true, std::memory_order_release);
    }
}

void DrawExitPrompt() {
    const char* title = L("Exit", "Beenden");
    if (g_exitPromptOpen && !ImGui::IsPopupOpen(title)) ImGui::OpenPopup(title);
    CenterPrompt();
    if (!BeginPrompt(title, &g_exitPromptOpen)) return;
    ImGui::TextUnformatted(L("Quit the game? Anything not saved is lost.", "Spiel beenden? Nicht Gespeichertes geht verloren."));
    ImGui::Dummy(ImVec2(0.0f, PromptEdge() * 0.3f));
    if (ImGui::Button(L("Quit", "Beenden"), ImVec2(Scaled(150.0f), 0.0f))) ExitForAuroraWindowClose();
    ImGui::SameLine(0.0f, PromptEdge());
    // B on the gamepad says no, like everywhere in the menu.
    if (ImGui::Button(L("Cancel", "Abbrechen"), ImVec2(Scaled(150.0f), 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)) g_exitPromptOpen = false;
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere(-1);
    if (!g_exitPromptOpen) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void DrawRestartPrompt() {
    const char* title = L("Restart needed", "Neustart n\xC3\xB6tig");
    if (g_restartPromptOpen && !ImGui::IsPopupOpen(title)) ImGui::OpenPopup(title);
    CenterPrompt();
    if (!BeginPrompt(title, &g_restartPromptOpen)) return;
    ImGui::TextUnformatted(NextStart());
    ImGui::Dummy(ImVec2(0.0f, PromptEdge() * 0.3f));
    if (ImGui::Button(L("Quit now", "Jetzt beenden"), ImVec2(Scaled(150.0f), 0.0f))) ExitForAuroraWindowClose();
    ImGui::SameLine(0.0f, PromptEdge());
    // B on the gamepad says no, like everywhere in the menu.
    if (ImGui::Button(L("Later", "Sp\xC3\xA4ter"), ImVec2(Scaled(150.0f), 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)) g_restartPromptOpen = false;
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere(-1);
    if (!g_restartPromptOpen) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void DrawDebugSettings() {
    // The level list reads and writes the variables of MadWorld or Zack & Wiki.
    if (!::GuestRegion::IsOtherGame(::GuestRegion::Current())) return;
    setup_menu::Section(L("Jump to a level", "In ein Level springen"));
    setup_menu::Note(L("For testing. Progress in the current level is lost.", "Zum Testen. Der Fortschritt im laufenden Level geht verloren."));
    if (!DebugRooms::Ready()) {
        setup_menu::Note(L("Start or load a game first and leave the pause menu.", "Zuerst ein Spiel beginnen oder laden und das Pausenmen\xC3\xBC verlassen."));
        return;
    }
    const auto request = [](uint32_t room) {
        DebugRooms::Request(room);
        SetTopBarVisible(false);
    };
    if (::GuestRegion::Current() == ::GuestRegion::Id::Rtzp08 &&
        setup_menu::Button(L("This level", "Dieses Level"), L("Finish now", "Jetzt beenden"))) {
        request(DebugRooms::kFinish);
    }
    const uint32_t current = DebugRooms::Current();
    for (const DebugRooms::Room& room : DebugRooms::List()) {
        char label[96];
        std::snprintf(label, sizeof(label), "%03X  %s", room.id, room.name.c_str());
        if (setup_menu::Button(label, room.id == current ? L("Start again", "Neu beginnen") : L("Go", "Los"))) request(room.id);
    }
}

void DrawGameSettings() {
    setup_menu::Section(L("Game", "Spiel"));
    static constexpr std::array<const char*, 6> kCodes{"", "de", "en", "fr", "it", "es"};
    const std::string current = RuntimeConfigFile::Get().language.value_or("");
    int language = static_cast<int>(std::find(kCodes.begin(), kCodes.end(), current) - kCodes.begin());
    if (language == static_cast<int>(kCodes.size())) language = -1;
    if (setup_menu::Choice(L("Language", "Sprache"), &language,
                           std::array{L("Like the system", "Wie das System"), "Deutsch", "English", "Fran\xC3\xA7" "ais", "Italiano", "Espa\xC3\xB1ol"})) {
        RuntimeConfigFile::SetLanguage(kCodes[static_cast<size_t>(language)]);
    }
    setup_menu::Help(L("The menu changes at once, the game itself with its next start.",
                       "Das Men\xC3\xBC wechselt sofort, das Spiel selbst beim n\xC3\xA4" "chsten Start."));
    bool skipStrap = RuntimeConfigFile::SkipStrapScreen();
    if (setup_menu::Toggle(L("Skip the Wii Remote warning at the start", "Wii-Hinweis beim Start \xC3\xBC" "berspringen"), &skipStrap)) {
        RuntimeConfigFile::SetSkipStrapScreen(skipStrap);
    }
    setup_menu::Help(L("The picture with the wrist strap before the logos.", "Das Bild mit der Handschlaufe vor den Logos."));
    setup_menu::Section(L("Menu", "Men\xC3\xBC"));
    int look = static_cast<int>(setup_menu::CurrentLook());
    if (setup_menu::Choice(L("Look", "Aussehen"), &look, std::array{L("Pirate", "Pirat"), L("Modern", "Modern")})) {
        setup_menu::SetLook(static_cast<setup_menu::Look>(look));
        RuntimeConfigFile::SetMenuLook(look == 1 ? "modern" : "pirate");
    }
    if (setup_menu::Toggle(L("Show this menu before the game", "Dieses Men\xC3\xBC vor dem Spiel zeigen"), &g_startMenuWanted)) {
        RuntimeConfigFile::SetStartMenu(g_startMenuWanted);
    }
    setup_menu::Help(L("In the game F10 opens it, or both sticks of the gamepad pressed in together.",
                       "Im Spiel \xC3\xB6" "ffnet es F10 oder beide Sticks des Gamepads zusammen eingedr\xC3\xBC" "ckt."));
}

void DrawModSettings() {
    setup_menu::Section(L("Mods and texture packs", "Mods und Texturpakete"));
    const auto& mods = ModFolders::List();
    const bool started = !g_startMenu.load(std::memory_order_acquire);
    for (size_t i = 0; i < mods.size(); ++i) {
        bool on = mods[i].enabled;
        if (setup_menu::Toggle(mods[i].name.c_str(), &on)) {
            GX_SYNC_INLINE();
            ModFolders::SetEnabled(i, on);
        }
        if (!mods[i].files) {
            setup_menu::Help(L("New textures. Works at once.", "Neue Texturen. Wirkt sofort."));
        } else if (started && mods[i].filesInUse != mods[i].enabled) {
            setup_menu::Help(L("Changes files of the game: works after the next start.", "\xC3\x84ndert Dateien des Spiels: wirkt erst nach dem n\xC3\xA4" "chsten Start."));
        } else {
            setup_menu::Help(L("Changes files of the game. Switch it before the game starts.", "\xC3\x84ndert Dateien des Spiels. Vor dem Spielstart umschalten."));
        }
    }
    if (mods.empty()) setup_menu::Note(L("There is no mod yet.", "Noch ist kein Mod da."));
    static const std::string folder = RuntimeConfigFile::PathToUtf8(ModFolders::Root());
    setup_menu::Note(L("Each mod is a folder in the mods folder. New ones appear after a restart:", "Jeder Mod ist ein Ordner im Mod-Ordner. Neue erscheinen nach einem Neustart:"));
    setup_menu::Note(folder.c_str());
}

constexpr std::array<setup_menu::Page, 6> kSetupPages{{
    {"GAME", "SPIEL", DrawGameSettings},
    {"PICTURE", "BILD", DrawGraphicsSettings},
    // The rebind prompt belongs to the page that opens it, so the page stays behind it.
    {"SOUND", "TON", [] { DrawAudioSettings(); DrawRebindPrompt(); }},
    {"CONTROLS", "STEUERUNG", [] { DrawControllerSettings(); DrawRebindPrompt(); }},
    {"MODS", "MODS", DrawModSettings},
    {"TEST", "TEST", DrawDebugSettings},
}};

std::array<setup_menu::Status, 3> MenuStatus() {
    std::string input = L("Mouse and keyboard", "Maus und Tastatur");
    if (Wiimote::Slot(0).attached) {
        input = L("Wii Remote", "Wii-Fernbedienung");
    } else if (SDL_Gamepad* pad = FirstGamepad()) {
        const char* name = SDL_GetGamepadName(pad);
        input = name != nullptr ? name : "Gamepad";
        if (input.size() > 24) input = input.substr(0, 22) + "...";
    }
    const bool ready = g_bootShadersReady.load(std::memory_order_relaxed);
    return {{{L("GAME", "SPIEL"), "Zack & Wiki (Europa)"}, {L("CONTROLS", "STEUERUNG"), input},
             {"SHADER", ready ? L("Ready", "Bereit") : L("In preparation", "In Vorbereitung")}}};
}

void DrawSetupMenu() {
    if (!g_topBarVisible) return;
    if (g_startMenu.load(std::memory_order_acquire)) Wiimote::PollTestInput(); // later the remote does it
    setup_menu::SetLanguage(SCGetLanguage_HLE());
    switch (setup_menu::Draw(kSetupPages, g_setupPage, std::exchange(g_setupOpened, false),
                             g_startMenu.load(std::memory_order_acquire), ShaderProgress(), MenuStatus())) {
    case setup_menu::Action::Close: SetTopBarVisible(false); break;
    case setup_menu::Action::Quit: g_exitPromptOpen = true; break;
    case setup_menu::Action::None: break;
    }
}

// Steam's desktop layout maps B to Escape on Valve controllers.
bool ValveControllerConnected() {
    int count = 0;
    SDL_JoystickID* ids = SDL_GetJoysticks(&count);
    bool found = false;
    for (int i = 0; ids != nullptr && i < count && !found; ++i) {
        found = SDL_GetJoystickVendorForID(ids[i]) == 0x28DE && SDL_GetJoystickProductForID(ids[i]) != 0x11FF;
    }
    SDL_free(ids);
    return found;
}

bool IsToggleKey(const SDL_Event& event, SDL_Scancode code) {
    return event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.scancode == code;
}

bool IsMouseActivity(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_WHEEL:
        return true;
    default:
        return false;
    }
}

// Runs on the thread that pumps SDL events (the same one that calls Draw), so
// the SDL cursor calls are safe here.
void UpdateCursorAutoHide() {
    const bool shouldHide =
        !g_topBarVisible && Clock::now() - g_lastMouseActivity >= kCursorAutoHideDelay;
    if (shouldHide == g_cursorHidden) {
        return;
    }
    g_cursorHidden = shouldHide;
    // ImGui_ImplSDL3_NewFrame calls SDL_ShowCursor every frame unless this flag is set.
    if (shouldHide) {
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        SDL_HideCursor();
    } else {
        ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
        SDL_ShowCursor();
    }
}

// Alt+Enter toggles the display mode inside aurora without going through the
// F10 combo, so the active mode is compared against the last persisted one
// every frame and written back on change.
void PersistDisplayModeIfChanged() {
    const int active = static_cast<int>(aurora_get_display_mode());
    if (active == g_activeDisplayMode) {
        return;
    }
    g_activeDisplayMode = g_displayMode = active;
    RuntimeConfigFile::SetDisplayMode(std::string(kDisplayModeConfigNames[static_cast<size_t>(active)]));
}

void ApplyInputBlockState() {
    const bool blocked = controller_mapping_wizard::IsActive() || g_rebind.active ||
                         g_exitPromptOpen || g_restartPromptOpen || g_topBarVisible || StartupScreenVisible();
    PADBlockInput(blocked);
    InputBindings::SetInputBlocked(blocked);
}
} // namespace

void InitializeRuntimeSettings() noexcept {
    setup_menu::LoadFonts();
    setup_menu::SetLook(RuntimeConfigFile::Get().menuLook.value_or("") == "modern" ? setup_menu::Look::Modern : setup_menu::Look::Pirate);
    PAD_HLE_SetRumbleEnabled(g_rumbleEnabled);
    InputBindings::Reload();
    controller_mapping_wizard::LoadPersistedMappings();
    ApplyConfiguredMappings();
    AudioBackend::Instance().SetMasterVolume(static_cast<float>(g_audioVolumePercent) / 100.0f);
    AudioBackend::Instance().SetMuted(g_audioMuted);
    MusicAttenuation::SetMusicVolume(static_cast<float>(g_musicVolumePercent) / 100.0f);
    MusicAttenuation::SetSoundEffectsVolume(static_cast<float>(g_soundEffectsVolumePercent) / 100.0f);
    MusicAttenuation::SetUiVolume(static_cast<float>(g_uiVolumePercent) / 100.0f);
    MusicAttenuation::SetVoicesVolume(static_cast<float>(g_voicesVolumePercent) / 100.0f);
    Wiimote::TheRemoteSpeaker().SetVolume(static_cast<float>(g_remoteVolumePercent) / 100.0f);
    Wiimote::TheRemoteSpeaker().SetAlwaysPc(RuntimeConfigFile::RemoteOnPc());
    MusicAttenuation::SetEnabled(g_attenuateMusicWhenMediaPlays);
    RuntimeGameGraphicsOptions::SetDisabledPostProcessingPaths(g_disabledPostProcessingPaths);
#if defined(__APPLE__)
    aurora_set_metalfx_spatial(g_metalFxSpatialUpscaling);
#endif
    const auto fps = std::find(kPictureFps.begin(), kPictureFps.end(), RuntimeConfigFile::PictureFps());
    g_pictureFpsChoice = fps == kPictureFps.end() ? 0 : static_cast<int>(fps - kPictureFps.begin());
    LimitResolutionForFrameRate();
    ApplyPictureFps();
    Wiimote::LatePointer::Install();
    ModFolders::ApplyTextures();
    ApplyPictureFilter();
    aurora_set_disable_copy_filter(g_disableCopyFilter);
    aurora_set_skip_unready_pipelines(g_skipUnreadyPipelines);
    VI_HLE_SetLateTickStart(g_lateTickStart);
    Wiimote::Bindings::Load();
    aurora_set_vblank_paced_presents(g_vblankPacedPresents);
    g_strapInputAccepted.store(false, std::memory_order_relaxed);
    g_startupDismissFrame.store(UINT64_MAX, std::memory_order_relaxed);
    g_bootShadersReady.store(false, std::memory_order_relaxed);
    g_bootShaderNotice = false;
    g_bootShaderTotal = 0;
    g_bootShaderWaitStart = {};
    PADBlockInput(false);
    InputBindings::SetInputBlocked(false);
}

void HandleEvents(const AuroraEvent* events) noexcept {
    if (!events) {
        return;
    }
    for (const AuroraEvent* ev = events; ev->type != AURORA_NONE; ++ev) {
        if (ev->type == AURORA_CONTROLLER_ADDED || ev->type == AURORA_CONTROLLER_REMOVED) {
            g_configuredControllerIndices.fill(std::numeric_limits<int32_t>::min());
        }
        if (ev->type != AURORA_SDL_EVENT) {
            continue;
        }
        controller_mapping_wizard::HandleSdlEvent(ev->sdl);
        if (g_rebind.active && !IsRemote(g_rebind.kind) && (IsToggleKey(ev->sdl, SDL_SCANCODE_BACKSPACE) ||
                                IsToggleKey(ev->sdl, SDL_SCANCODE_DELETE))) {
            CompleteRebind(g_rebind.kind == RebindKind::Controller ? PAD_NATIVE_BUTTON_DISABLED
                                                                  : static_cast<uint32_t>(PAD_KEY_INVALID));
        }
        if (!g_rebind.active && IsToggleKey(ev->sdl, SDL_SCANCODE_F10)) {
            SetTopBarVisible(!g_topBarVisible);
            ApplyInputBlockState();
        }
        // Without a keyboard: both sticks pressed in together. In the game they only level the remote.
        if (!g_rebind.active && ev->sdl.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
            (ev->sdl.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_STICK || ev->sdl.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_STICK)) {
            SDL_Gamepad* pad = SDL_GetGamepadFromID(ev->sdl.gbutton.which);
            if (pad != nullptr && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_STICK) && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_STICK) &&
                !g_startMenu.load(std::memory_order_acquire)) {
                SetTopBarVisible(!g_topBarVisible);
                ApplyInputBlockState();
            }
        }
        if (!g_rebind.active && g_muteHotkey != PAD_KEY_INVALID &&
            IsToggleKey(ev->sdl, static_cast<SDL_Scancode>(g_muteHotkey))) {
            g_audioMuted = !g_audioMuted;
            AudioBackend::Instance().SetMuted(g_audioMuted);
            RuntimeConfigFile::SetAudioMuted(g_audioMuted);
        }
        if (!g_rebind.active && IsToggleKey(ev->sdl, SDL_SCANCODE_ESCAPE)) {
            if (g_restartPromptOpen) {
                g_restartPromptOpen = false;
            } else if (g_exitPromptOpen) {
                g_exitPromptOpen = false;
            } else if (g_topBarVisible) {
                // An open list or prompt closes first; ImGui handles that itself.
                if (g_popupOpen) {
                } else if (g_setupPage != setup_menu::kHome) {
                    g_setupPage = setup_menu::kHome;
                } else if (g_startMenu.load(std::memory_order_acquire)) {
                    g_exitPromptOpen = true;
                } else {
                    SetTopBarVisible(false);
                }
            } else if (!ValveControllerConnected() && !Wiimote::Bindings::IsBound(SDL_SCANCODE_ESCAPE)) {
                g_exitPromptOpen = true;
            }
            ApplyInputBlockState();
        }
        Wiimote::Mouse::HandleEvent(ev->sdl);
        if (g_rebind.active && g_rebind.kind == RebindKind::RemoteKey && ev->sdl.type == SDL_EVENT_MOUSE_WHEEL && ev->sdl.wheel.y != 0) {
            CompleteRebind(static_cast<uint32_t>(ev->sdl.wheel.y > 0 ? Wiimote::Bindings::kWheelUp : Wiimote::Bindings::kWheelDown));
        }
        if (IsMouseActivity(ev->sdl)) {
            g_lastMouseActivity = Clock::now();
        }
    }
}

void ReleaseControllers() noexcept {
    // Aurora drives the LED white on first PADRead and never clears it, and the
    // exit paths terminate the process outright, so do it here.
    bool queued = false;
    for (uint32_t port = 0; port < PAD_MAX_CONTROLLERS; ++port) {
        const s32 index = PADGetIndexForPort(port);
        if (index < 0) continue;
        if (SDL_Gamepad* pad = PADGetSDLGamepadForIndex(static_cast<u32>(index))) {
            SDL_SetGamepadLED(pad, 0, 0, 0);
            queued = true;
        }
    }
    constexpr std::array<uint32_t, PAD_MAX_CONTROLLERS> stopAll{
        PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD};
    PADControlAllMotors(stopAll.data());
    Wiimote::Shutdown();
    // SDL hands LED and rumble reports to its own HIDAPI sender thread rather
    // than writing them here, so without this the process dies before the
    // controller ever receives them.
    if (queued) SDL_Delay(120);
}

void Draw() noexcept {
    // ImGui is only touched on this thread; the render worker replays a frozen copy.
    ApplyConfiguredMappings();
    PersistDisplayModeIfChanged();
    UpdateCursorAutoHide();
    UpdateBootShaderState();
    if (g_topBarVisible || g_exitPromptOpen || g_restartPromptOpen || controller_mapping_wizard::IsActive() ||
        ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        const setup_menu::Theme theme;
        DrawSetupMenu();
        DrawExitPrompt();
        DrawRestartPrompt();
        controller_mapping_wizard::Draw();
        g_popupOpen = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
    }
    // While a key is asked for, it must not press a button of the prompt.
    constexpr ImGuiConfigFlags kNavigation = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    ImGuiConfigFlags& flags = ImGui::GetIO().ConfigFlags;
    flags = g_topBarVisible && !g_rebind.active ? flags | kNavigation : flags & ~kNavigation;
    if (!g_topBarVisible) {
        if (!StartupScreenVisible()) {
            DrawControlHints();
            DrawShaderCompilationStatus(0.0f);
        }
        DrawFpsOverlay(0.0f);
    }
    ApplyInputBlockState();
    DrawStartupScreen();
}

void OpenStartMenu(bool allowed) noexcept {
    if (!allowed || !g_startMenuWanted) return ApplyDisplayMode();
    SetTopBarVisible(true);
    g_startMenu.store(true, std::memory_order_release);
}

bool StartMenuOpen() noexcept { return g_startMenu.load(std::memory_order_acquire); }

bool BootShadersReady() noexcept { return g_bootShadersReady.load(std::memory_order_acquire); }

bool StartupScreenVisible() noexcept {
    return !g_strapInputAccepted.load(std::memory_order_acquire) ||
           !g_bootShadersReady.load(std::memory_order_acquire) ||
           g_presentedFrame < g_startupDismissFrame.load(std::memory_order_relaxed);
}

void NotifyStrapInputAccepted() noexcept {
    bool expected = false;
    if (g_strapInputAccepted.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        g_startupDismissFrame.store(g_presentedFrame + kStrapTransitionCoverFrames,
                                    std::memory_order_release);
    }
}

void AdvancePresentedFrame() noexcept { ++g_presentedFrame; }
} // namespace settings_overlay
