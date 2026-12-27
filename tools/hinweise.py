#!/usr/bin/env python3
"""Loesungshinweise und Gestenfilme der eigenen Disc als Bilder: hinweise.py [ORDNER, Vorgabe work/hinweise].

Hint/htSTG_xx_yy.ppg     Seiten: 'pCMP', gepackte Groesse, 0x200, Groesse, zlib -> 320x224 CMPR
Hint/*.mds, Movie/Remocon/*.mds   Filme: je Bild drei zlib-Stuecke: welche 4x4-Bloecke neu sind (1 Bit je Block), Farben, Muster
Das Ergebnis ist Spielinhalt und bleibt in work/.
"""
import glob, os, struct, sys, zlib

WIDTH, HEIGHT = 320, 224
BLOCKS = WIDTH * HEIGHT // 16


def pages(data):
    p = 0
    while data[p:p + 4] == b"pCMP":
        packed, _, size = struct.unpack_from(">III", data, p + 4)
        page = zlib.decompress(data[p + 16:p + packed])
        assert len(page) == size, "Seite unvollstaendig"
        yield page
        p = (p + packed + 3) & ~3  # die Groesse zaehlt den Kopf mit


def frames(data):
    """Liefert je Bild die fertigen CMPR-Bloecke (Farben und Muster wieder verschraenkt)."""
    assert data[:4] == b"MDSV", "kein Film"
    assert struct.unpack_from(">HH", data, 6) == (WIDTH, HEIGHT), "andere Groesse"
    count, p = struct.unpack_from(">I", data, 12)[0], 0x20
    colors, bits = [bytes(4)] * BLOCKS, [bytes(4)] * BLOCKS
    for i in range(count):
        number, *sizes = struct.unpack_from(">4I", data, p + 0x30)
        assert data[p:p + 4] == b"MDFD" and number == i + 1, f"Bild {i} nicht gefunden"
        p += 0x40
        parts = []
        for size in sizes:
            if size: parts.append(zlib.decompress(data[p:p + size]))
            p += size
        p = (p + 31) & ~31
        if not any(sizes):  # nichts geaendert
            parts = [bytes(BLOCKS // 8), b"", b""]
        changed = [b for b in range(BLOCKS) if parts[0][b >> 3] >> (7 - (b & 7)) & 1]
        assert len(changed) * 4 == len(parts[1]) == len(parts[2]), f"Bild {i}: Blockzahl passt nicht"
        for n, b in enumerate(changed):
            colors[b], bits[b] = parts[1][n * 4:n * 4 + 4], parts[2][n * 4:n * 4 + 4]
        yield b"".join(c + m for c, m in zip(colors, bits))


def picture(cmpr):
    from PIL import Image
    out, at = bytearray(WIDTH * HEIGHT * 3), 0
    for by in range(0, HEIGHT, 8):
        for bx in range(0, WIDTH, 8):
            for sy, sx in ((0, 0), (0, 4), (4, 0), (4, 4)):
                a, b, m = struct.unpack_from(">HHI", cmpr, at)
                at += 8
                p = [((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31) for c in (a, b)]
                if a > b: p += [tuple((2 * x + y) // 3 for x, y in zip(*p)), tuple((x + 2 * y) // 3 for x, y in zip(*p))]
                else: p += [tuple((x + y) // 2 for x, y in zip(*p)), (0, 0, 0)]
                for k in range(16):
                    o = ((by + sy + (k >> 2)) * WIDTH + bx + sx + (k & 3)) * 3
                    out[o:o + 3] = bytes(p[m >> (30 - 2 * k) & 3])
    return Image.frombytes("RGB", (WIDTH, HEIGHT), bytes(out))


def sheet(images, columns, path):
    from PIL import Image
    rows = -(-len(images) // columns)
    result = Image.new("RGB", (columns * WIDTH, rows * HEIGHT))
    for i, image in enumerate(images): result.paste(image, (i % columns * WIDTH, i // columns * HEIGHT))
    result.save(path)


def convert(job):
    path, target = job
    data = open(path, "rb").read()
    if path.endswith(".ppg"):
        sheet([picture(p) for p in pages(data)], 5, f"{target}/{os.path.basename(path)[:-4]}.png")
    else:
        film = list(frames(data))
        sheet([picture(film[i * (len(film) - 1) // 7]) for i in range(8)], 4, f"{target}/{os.path.basename(path)[:-4]}.png")


if __name__ == "__main__":
    from multiprocessing import Pool
    if len(sys.argv) > 1 and sys.argv[1].startswith("-"): sys.exit(__doc__)
    target = sys.argv[1] if len(sys.argv) > 1 else "work/hinweise"
    os.makedirs(target, exist_ok=True)
    paths = [p for g in ("Hint/*.ppg", "Hint/*.mds", "Movie/Remocon/*.mds") for p in sorted(glob.glob("work/disc/files/" + g))]
    with Pool(4) as pool: pool.map(convert, [(p, target) for p in paths], chunksize=4)
    print(len(paths), "Dateien nach", target)
