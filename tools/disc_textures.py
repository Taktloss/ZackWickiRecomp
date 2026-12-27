#!/usr/bin/env python3
"""Texturen der eigenen Disc als PNG, benannt wie bei Dolphin (tex1_BREITExHOEHE_HASH[_PALETTE]_FORMAT).

disc_textures.py [ZIEL=work/texturen]      ZIEL/<art>/tex1_….png, art: modell, effekt, oberflaeche, schrift, hinweis, illustration
disc_textures.py --vergleich ORDNER [ZIEL]  gegen Cache/texture_dumps eines Testlaufs (texture_dumps = true)
Gelesen werden TEX0/PLT0 (.brres, auch in .arc), TPL (auch in .arc), .breft, .brfnt, .ppg und .bmp. Das Ergebnis ist Spielinhalt.
"""
import collections, glob, io, os, struct, sys, zlib
import numpy as np
import xxhash
from PIL import Image

ROOT = "work/disc/files"
KINDS = ("modell", "effekt", "oberflaeche", "schrift", "hinweis", "illustration")
BLOCK = {0: (8, 8, 4), 1: (8, 4, 8), 2: (8, 4, 8), 3: (4, 4, 16), 4: (4, 4, 16), 5: (4, 4, 16), 6: (4, 4, 32),
         8: (8, 8, 4), 9: (8, 4, 8), 10: (4, 4, 16), 14: (8, 8, 4)}  # Format: Blockbreite, Blockhoehe, Bit je Punkt


def size_of(w, h, f):
    bw, bh, bits = BLOCK[f]
    return (w + bw - 1) // bw * ((h + bh - 1) // bh) * bw * bh * bits // 8


def rgb565(v):
    v = v.astype(np.uint32)
    r, g, b = v >> 11, v >> 5 & 63, v & 31
    return np.stack([r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2, np.full_like(v, 255)], -1).astype(np.uint8)


def rgb5a3(v):
    v = v.astype(np.uint32)
    r, g, b = v >> 10 & 31, v >> 5 & 31, v & 31
    solid = np.stack([r << 3 | r >> 2, g << 3 | g >> 2, b << 3 | b >> 2, np.full_like(v, 255)], -1)
    a = v >> 12 & 7
    clear = np.stack([(v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17, a << 5 | a << 2 | a >> 1], -1)
    return np.where((v >> 15)[..., None] == 1, solid, clear).astype(np.uint8)


def ia8(v): return np.stack([v & 255] * 3 + [v >> 8], -1).astype(np.uint8)


def colors(data, kind): return (ia8, rgb565, rgb5a3)[kind](np.frombuffer(data, ">u2").astype(np.uint32))


def untile(px, w, h, bw, bh):  # Punkte in Blockreihenfolge -> Bild
    cols, rows = (w + bw - 1) // bw, (h + bh - 1) // bh
    return px.reshape(rows, cols, bh, bw, *px.shape[1:]).swapaxes(1, 2).reshape(rows * bh, cols * bw, *px.shape[1:])[:h, :w]


def cmpr(raw, w, h):
    b = np.frombuffer(raw, np.uint8).reshape(-1, 8)
    c0, c1 = (b[:, i].astype(np.uint32) << 8 | b[:, i + 1] for i in (0, 2))
    p0, p1 = rgb565(c0).astype(np.int32), rgb565(c1).astype(np.int32)
    four = (c0 > c1)[:, None]
    p2 = np.where(four, (p0 * 5 + p1 * 3) >> 3, (p0 + p1) >> 1)
    p3 = np.where(four, (p0 * 3 + p1 * 5) >> 3, (p0 + p1) >> 1)
    p3[~four[:, 0], 3] = 0
    pal = np.stack([p0, p1, p2, p3], 1)
    idx = b[:, 4:, None] >> np.array([6, 4, 2, 0]) & 3
    px = np.take_along_axis(pal, idx.reshape(-1, 16, 1).astype(np.int64), 1).astype(np.uint8)
    px = px.reshape(-1, 4, 4, 4, 4)  # je 8x8 vier Teilbloecke
    px = px.reshape(-1, 2, 2, 4, 4, 4).swapaxes(2, 3).reshape(-1, 8, 8, 4)
    return untile(px.reshape(-1, 4), w, h, 8, 8)


def decode(raw, w, h, f, pal=None):
    if f == 14: return cmpr(raw, w, h)
    bw, bh, bits = BLOCK[f]
    if f == 6:
        b = np.frombuffer(raw, np.uint8).reshape(-1, 2, 16, 2)
        return untile(np.stack([b[:, 0, :, 1], b[:, 1, :, 0], b[:, 1, :, 1], b[:, 0, :, 0]], -1).reshape(-1, 4), w, h, 4, 4)
    if bits == 4:
        b = np.frombuffer(raw, np.uint8); v = np.stack([b >> 4, b & 15], -1).reshape(-1)
    elif bits == 8: v = np.frombuffer(raw, np.uint8)
    else: v = np.frombuffer(raw, ">u2").astype(np.uint32)
    if f == 0: px = np.stack([v * 17] * 4, -1)
    elif f == 1: px = np.stack([v] * 4, -1)
    elif f == 2: px = np.stack([(v & 15) * 17] * 3 + [(v >> 4) * 17], -1)
    elif f in (3, 4, 5): px = (ia8, rgb565, rgb5a3)[f - 3](v)
    else:
        table = np.zeros((1 << 14, 4), np.uint8); table[:len(pal)] = pal
        px = table[v.astype(np.uint32) & 0x3FFF]
    return untile(px.astype(np.uint8), w, h, bw, bh)


def referenced(raw, f):  # benutzter Bereich der Palette, wie Aurora und Dolphin ihn pruefen
    b = np.frombuffer(raw, np.uint8)
    v = np.concatenate([b >> 4, b & 15]) if f == 8 else b if f == 9 else np.frombuffer(raw, ">u2") & 0x3FFF
    return int(v.min()), int(v.max())


class Texture:
    def __init__(self, art, w, h, f, raw, palette=None, kind=0, source=""):
        self.art, self.w, self.h, self.f, self.raw, self.palette, self.kind, self.source = art, w, h, f, raw, palette, kind, source
        self.name = "tex1_%dx%d_%016x" % (w, h, xxhash.xxh64_intdigest(raw))
        if f in (8, 9, 10):
            lo, hi = referenced(raw, f)
            if 2 * (hi + 1) > len(palette): raise ValueError("Palette zu klein")
            self.name += "_%016x" % xxhash.xxh64_intdigest(palette[2 * lo:2 * hi + 2])
        self.name += "_%d" % f

    def image(self): return decode(self.raw, self.w, self.h, self.f, colors(self.palette, self.kind) if self.palette else None)


def valid(w, h, f): return f in BLOCK and 0 < w <= 1024 and 0 < h <= 1024


def find(data, magic):
    at = data.find(magic)
    while at >= 0:
        yield at
        at = data.find(magic, at + 1)


def string(data, at): return data[at:data.index(b"\0", at)]


def from_brres(data, source):
    for start in find(data, b"bres\xfe\xff"):
        size, = struct.unpack_from(">I", data, start + 8)
        res = data[start:start + size]
        palettes = {}
        for at in find(res, b"PLT0"):
            offset, name, kind, count = struct.unpack_from(">IIIH", res, at + 0x10)
            if kind < 3 and at + offset + 2 * count <= len(res):
                palettes[string(res, at + name)] = (res[at + offset:at + offset + 2 * count], kind)
        for at in find(res, b"TEX0"):
            offset, name, _, w, h, f = struct.unpack_from(">IIIHHI", res, at + 0x10)
            if not valid(w, h, f): continue
            raw = res[at + offset:at + offset + size_of(w, h, f)]
            if f not in (8, 9, 10):
                yield Texture("modell", w, h, f, raw, source=source); continue
            own = palettes.get(string(res, at + name))
            for palette, kind in [own] if own else palettes.values():  # ohne gleichnamige Palette: alle der Datei
                try: yield Texture("modell", w, h, f, raw, palette, kind, source)
                except ValueError: pass


def from_tpl(data, source):
    for start in find(data, b"\0\x20\xaf\x30"):
        count, table = struct.unpack_from(">II", data, start + 4)
        if table != 12 or not 0 < count < 1000: continue
        for i in range(count):
            image, palette = struct.unpack_from(">II", data, start + 12 + 8 * i)
            h, w, f, offset = struct.unpack_from(">HHII", data, start + image)
            if not valid(w, h, f): continue
            raw, pal, kind = data[start + offset:start + offset + size_of(w, h, f)], None, 0
            if palette:
                entries, _, kind, at = struct.unpack_from(">HHII", data, start + palette)
                pal = data[start + at:start + at + 2 * entries]
            if f in (8, 9, 10) and not pal: continue
            yield Texture("oberflaeche", w, h, f, raw, pal, kind, source)


def from_breft(data, source):
    head = 0x18 + struct.unpack_from(">I", data, 0x18)[0]
    count, = struct.unpack_from(">H", data, head + 4)
    at = head + 8
    for _ in range(count):
        length, = struct.unpack_from(">H", data, at)
        entry = head + struct.unpack_from(">I", data, at + 2 + length)[0]
        at += 2 + length + 8
        w, h, size, f, kind, entries, tlut = struct.unpack_from(">HHIBBHI", data, entry + 4)
        if not valid(w, h, f): continue
        pal = data[entry + 0x20 + size:entry + 0x20 + size + 2 * entries] if f in (8, 9, 10) else None
        yield Texture("effekt", w, h, f, data[entry + 0x20:entry + 0x20 + size_of(w, h, f)], pal, kind, source)


def from_brfnt(data, source):
    at = data.index(b"TGLP") + 8
    size, count, f, _, _, w, h, offset = struct.unpack_from(">IHHHHHHI", data, at + 4)
    for i in range(count):
        yield Texture("schrift", w, h, f & 0x7FFF, data[offset + i * size:offset + i * size + size_of(w, h, f & 0x7FFF)], source=source)


def from_ppg(data, source):
    from hinweise import pages
    try:
        for raw in pages(data):  # die Laenge verraet die Groesse; _XL.ppg der Stufen und pn.ppg enthalten anderes
            for w, h in ((320, 224), (832, 456), (608, 456)):
                if len(raw) == size_of(w, h, 14): yield Texture("hinweis", w, h, 14, raw, source=source)
    except zlib.error: pass  # Platzhalter und Seiten in anderer Verpackung


def from_bmp(data, source):  # das Spiel rechnet sie beim Laden in RGB565 um
    a = np.asarray(Image.open(io.BytesIO(data)).convert("RGB")).astype(np.uint32)
    h, w = a.shape[:2]
    if w % 4 or h % 4: return
    v = (a[..., 0] >> 3 << 11 | a[..., 1] >> 2 << 5 | a[..., 2] >> 3).astype(">u2")
    yield Texture("illustration", w, h, 4, v.reshape(h // 4, 4, w // 4, 4).swapaxes(1, 2).tobytes(), source=source)


READERS = {".bmp": [from_bmp], ".brres": [from_brres], ".arc": [from_brres, from_tpl], ".tpl": [from_tpl], ".breft": [from_breft], ".brfnt": [from_brfnt], ".ppg": [from_ppg]}


def read_file(path):
    data, found = open(path, "rb").read(), {}
    for reader in READERS.get(os.path.splitext(path)[1].lower(), []):
        for t in reader(data, os.path.relpath(path, ROOT)):
            if len(t.raw) == size_of(t.w, t.h, t.f): found.setdefault(t.name, t)  # sonst zufaellige Bytefolge
    return found


def export(args):
    path, target = args
    out = []
    for t in read_file(path).values():
        file = f"{target}/{t.art}/{t.name}.png"
        if not os.path.exists(file):
            part = f"{file}.{os.getpid()}.part"  # mehrere Prozesse koennen dieselbe Textur finden
            Image.fromarray(t.image(), "RGBA").save(part, "PNG", compress_level=1); os.replace(part, file)
        out.append((t.art, t.name, t.source))
    return out


def compare(dumps, target):
    have = {os.path.basename(p)[:-4]: p for p in glob.glob(target + "/*/tex1_*.png")}
    names = [os.path.basename(p)[:-4] for p in sorted(glob.glob(dumps + "/tex1_*.dds"))]
    differ = []
    for n in names:
        if n not in have: continue
        d = open(f"{dumps}/{n}.dds", "rb").read(); h, w = struct.unpack_from("<2I", d, 12)
        a = np.frombuffer(d, np.uint8, h * w * 4, 128).reshape(h, w, 4).astype(int); b = np.asarray(Image.open(have[n])).astype(int)
        if np.abs(a - b).max() > 8: differ.append((n, int(np.abs(a - b).max())))
    missing = [n for n in names if n not in have]
    print(f"{len(names)} im Spiel gesehen, {len(names) - len(missing)} auf der Disc gefunden, {len(differ)} davon mit anderem Bild")
    for n, d in differ[:10]: print("  anders:", n, "Abweichung bis", d)
    print("  nicht gefunden, nach Groesse und Format:", collections.Counter((n.split("_")[1], n.split("_")[-1]) for n in missing).most_common(20))
    return missing


if __name__ == "__main__":
    args = sys.argv[1:]
    if args and args[0] == "--vergleich": compare(args[1], args[2] if len(args) > 2 else "work/texturen"); sys.exit()
    if args and args[0].startswith("-"): sys.exit(__doc__)
    from multiprocessing import Pool
    target = args[0] if args else "work/texturen"
    for art in KINDS: os.makedirs(f"{target}/{art}", exist_ok=True)
    paths = [os.path.join(d, f) for d, _, fs in os.walk(ROOT) for f in fs if os.path.splitext(f)[1].lower() in READERS]
    paths.sort(key=os.path.getsize, reverse=True)
    with Pool(4) as pool: found = [x for part in pool.imap_unordered(export, [(p, target) for p in paths]) for x in part]
    with open(f"{target}/liste.txt", "w") as out: out.writelines("\t".join(x) + "\n" for x in sorted(set(found)))
    kinds = {(a, n) for a, n, _ in found}
    print({a: len([1 for x, _ in kinds if x == a]) for a in KINDS})
