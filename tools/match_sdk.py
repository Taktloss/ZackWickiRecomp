#!/usr/bin/env python3
"""Ordnet die Ersatzfunktionen der Laufzeit (Adressen aus Mario Kart Wii PAL) und SDK-Variablen Zack & Wiki PAL zu.

Aufruf im Projektordner: match_sdk.py <MadWorldRecomp-Ordner> <Ausgabeordner>
Schreibt natives_map.txt (Funktionen) und vorschlag_daten.txt (Variablen, zum Pruefen).
Zwei unabhaengige Belege je Funktion:
  Name  gleicher Name in sdk_map.txt (USA -> Europa) oder in der Liste von decomp-toolkit
  Code  gleicher Maschinencode wie die Funktion, die in MadWorld an dieser Stelle ersetzt wird und dort im Spiel erprobt ist.
        Sprungziele, Adressen und SDA-Abstaende sind dabei ausgeblendet. Mehrdeutige kleine Funktionen entscheidet die Reihenfolge.
HAND: am Maschinencode bestimmt, geht vor. Widersprechen sich die Belege, bleibt die Funktion unzugeordnet und wird gemeldet.
"""
import collections, difflib, glob, re, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_function_map

ROOT = Path(__file__).resolve().parent.parent
# Aus dem Maschinencode: gleiche Groesse und Reihenfolge wie in Mario Kart Wii, dazu Aufrufe und Variablen angesehen
HAND = {
    0x8016EBA4: 0x802B4EB4,  # GXPokeAlphaRead, in der Mario-Kart-Liste falsch benannt
    0x80124094: 0x802A2E90,  # AICheckInit
    0x8016D9F0: 0x802B3E88,  # GXGetVtxDesc
    0x8016E04C: 0x802B4454,  # GXGetVtxAttrFmt
    0x80170BE8: 0x802B6DD8,  # GXInitTexObjUserData
    0x80170BF8: 0x802B6DE8,  # GXGetTexObjAll
    0x80170CBC: 0x802B6EA0,  # GXGetTexObjLODAll
    0x801733E0: 0x802B8F3C,  # GXGetViewportv
    0x80194070: 0x802D1F78,  # IOS_Seek
    0x8019B43C: 0x802D2EBC, 0x8019B524: 0x802D2F30,  # NANDCreate, NANDPrivateCreateAsync
    0x8019B59C: 0x802D2FA8, 0x8019B6E4: 0x802D3058,  # NANDDelete, NANDPrivateDeleteAsync
    0x8019B7A4: 0x802D3118, 0x8019B80C: 0x802D3180,  # NANDRead, NANDReadAsync
    0x8019B884: 0x802D31F8, 0x8019B8EC: 0x802D3260,  # NANDWrite, NANDWriteAsync
    0x8019BCC8: 0x802D34B4,  # NANDPrivateCreateDirAsync
    0x8019CB74: 0x802D3CE0, 0x8019CF28: 0x802D4014,  # NANDSafeOpen, NANDSafeClose
    0x8019E7B4: 0x802D4F5C,  # NANDPrivateGetTypeAsync
    0x801A1894: 0x8028BDF0, 0x801A18B8: 0x8028BE14,  # LCLoadBlocks, LCStoreBlocks (in MadWorld vertauscht zugeordnet)
    0x801A4EC4: 0x8028E884,  # OSFatal
    0x801A856C: 0x80291664, 0x801A8688: 0x80291828, 0x801A8858: 0x802918B4,  # OSShutdownSystem, OSRestart, OSReturnToMenu
    0x801AB75C: 0x8029428C,  # OSSetPowerCallback, schreibt PowerCallback
    0x801AF0DC: 0x802A2C34,  # PADReset
    0x801B1CAC: 0x802D6EF0,  # SCGetEuRgb60Mode
    0x801B1F00: 0x802D7120, 0x801B1F68: 0x802D7188, 0x801B1FBC: 0x802D71DC,  # DpdSensibility, Get/SetWpadMotorMode
    0x801B1FC4: 0x802D71E4, 0x801B2018: 0x802D7238, 0x801B206C: 0x802D728C,  # SensorBarPosition, Get/SetWpadSpeakerVolume
    0x801B23A0: 0x802D7400,  # SCGetProductArea
    0x8016D138: None,  # GXDisableBreakPt gibt es hier nicht
}
SDA_OPS = set(range(32, 56)) | {14, 56, 57, 60, 61}


class Game:
    def __init__(self, folder, symbols, sda):
        self.sda = sda
        self.sections = make_function_map.sections((folder / "work/disc/sys/main.dol").read_bytes())
        self.size, self.names, self.objects = {}, collections.defaultdict(set), []
        for line in Path(symbols).read_text().splitlines():
            m = re.match(r"(\S+) = \S+?:0x([0-9A-Fa-f]{8}); // type:(\w+)(?: size:0x([0-9A-Fa-f]+))?", line)
            if m and m[3] == "function" and int(m[4] or "0", 16):
                self.size[int(m[2], 16)] = int(m[4], 16); self.names[int(m[2], 16)].add(m[1])
        self.order = sorted(self.size)
        self.index = {a: i for i, a in enumerate(self.order)}

    def words(self, start, end=None):
        end = end or start + self.size[start]
        for base, words, _ in self.sections:
            if base <= start < base + 4 * len(words): return words[(start - base) // 4:(end - base) // 4]
        return []

    def scan(self, start):
        """(Woerter ohne Adressen, Datenzugriffe [(Wortnummer, Adresse)])"""
        masked, refs, hi = [], [], {}
        for k, w in enumerate(self.words(start)):
            op, d, a, low = w >> 26, w >> 21 & 31, w >> 16 & 31, w & 0xFFFF
            signed = (low ^ 0x8000) - 0x8000
            if op == 18:
                masked.append(w & 0xFC000003)
                if w & 1: hi = {r: v for r, v in hi.items() if r > 12}
                continue
            if op == 15 and a == 0 and low >= 0x8000:
                hi[d] = low << 16; masked.append(w & 0xFFFF0000); continue
            if op in SDA_OPS and a in self.sda:
                refs.append((k, self.sda[a] + signed & 0xFFFFFFFF)); masked.append(w & 0xFFFF0000); continue
            if op in SDA_OPS and a in hi and hi[a] >> 24 not in (0xCC, 0xCD, 0xC0):
                value = hi[a] + signed & 0xFFFFFFFF
                refs.append((k, value)); masked.append(w & 0xFFFF0000)
                if op == 14: hi[d] = value
                elif op < 48 and d in hi and op not in (36, 37, 38, 39, 44, 45, 47): hi.pop(d)
                continue
            masked.append(w)
            if op in (7, 8, 12, 13, 14, 15, 32, 33, 34, 35, 40, 41, 42, 43): hi.pop(d, None)
            elif op in (20, 21, 23, 24, 25, 26, 27, 28, 29, 31): hi.pop(a, None)
        return tuple(masked), refs


def variants(name):
    """Mario Kart schreibt DVD::ReadPrio, die SDK-Listen DVDReadPrio."""
    result = {name, name.replace("RVL::", "")}
    for x in list(result):
        if "::" in x:
            space, _, rest = x.rpartition("::"); under = re.match(r"_*", rest)[0]
            flat = space.replace("::", "")
            result |= {flat + rest, space + rest, under + flat + rest[len(under):], space + "_" + rest}
    return result


def align(left, right, lo, hi):
    """MadWorld-Funktion -> Zack-Funktion ueber gleichen Code, eindeutige zuerst, dann nach Reihenfolge dazwischen."""
    a = [f for f in left.order if lo <= f < hi]
    fa, fb = {f: left.scan(f)[0] for f in a}, {f: right.scan(f)[0] for f in right.order}
    byb, bya = collections.defaultdict(list), collections.Counter(fa.values())
    for f, code in fb.items(): byb[code].append(f)
    sure = {f: byb[fa[f]][0] for f in a if bya[fa[f]] == 1 and len(byb[fa[f]]) == 1 and len(fa[f]) >= 6}
    result = {f: (g, "Code") for f, g in sure.items()}
    # mehrdeutige: von sicheren Nachbarn aus in gleicher Reihenfolge weitergehen
    changed = True
    while changed:
        changed = False
        for f, (g, _) in list(result.items()):
            for step in (1, -1):
                i, j = left.index[f] + step, right.index[g] + step
                if not (0 <= i < len(left.order) and 0 <= j < len(right.order)): continue
                x, y = left.order[i], right.order[j]
                if x in fa and x not in result and fa[x] == fb[y] and y not in {v[0] for v in result.values()}:
                    result[x] = (y, "Folge"); changed = True
    return result, fa, fb


def main(madworld, out):
    madworld, out = Path(madworld).expanduser(), Path(out)
    zack = Game(ROOT, ROOT / "work/dtk/symbols.txt", {13: 0x806E9A20, 2: 0x806ECF40})
    mad = Game(madworld, madworld / "work/dtk/symbols.txt", {13: 0x8071F720, 2: 0x80720720})
    for line in open(ROOT / "projects/rtzp08/sdk_map.txt"):
        if line[0] != "#": parts = line.split(); zack.names[int(parts[1], 16)].add(parts[3])
    byname = collections.defaultdict(set)
    for a, names in zack.names.items():
        for n in names: byname[n].add(a)
    kart = {}
    for line in open(ROOT / "engine/wiicompiled/projects/mkwii/MAP.txt"):
        p = line.split()
        if len(p) >= 2 and re.fullmatch(r"(0x)?[0-9a-fA-F]{8}", p[0]) and not re.search(r"_caseD_|_switch$|::switch", p[-1]): kart[int(p[0], 16)] = p[-1]
    used = set()
    for pattern in ("src/**/*.cpp", "src/**/*.h", "include/**/*.h"):
        for f in glob.glob(str(ROOT / "engine/wiicompiled/runtime" / pattern), recursive=True):
            used |= {int(x, 16) for x in re.findall(r"(?<![0-9a-fA-F])(8[0-9a-fA-F]{7})(?![0-9a-fA-F])", open(f, errors="ignore").read())}
    tomad = {}
    for line in open(madworld / "projects/rzzp8p/sdk_map.txt"):
        if line[0] != "#":
            p = line.split()
            if p[1][0] != "-": tomad[int(p[0], 16)] = int(p[1], 16)
    aligned, fa, fb = align(mad, zack, 0x802E4000, 0x8037E000)
    rows, missing, clash = [], [], []
    for a in sorted(used & set(kart)):
        name = kart[a]
        if a >= 0x80244DE0: continue
        named = set().union(*(byname.get(v, set()) for v in variants(name)))
        code = aligned.get(tomad.get(a))
        if a in HAND: target, proof = HAND[a], "Hand"; code = None
        elif code and named and code[0] not in named:
            clash.append((a, name, code, sorted(named))); target = None
        elif code and len(named) >= 1: target, proof = code[0], "Name+" + code[1]
        elif code: target, proof = code
        elif len(named) == 1: target, proof = named.pop(), "Name"
        else: target = None
        if target is None: missing.append((a, name)); continue
        # Aehnlichkeit mit MadWorld, wenn der Code nicht gleich ist
        if proof == "Name" and tomad.get(a) in mad.size:
            ratio = difflib.SequenceMatcher(None, fa.get(tomad[a]) or mad.scan(tomad[a])[0], fb[target], autojunk=False).ratio()
            proof = f"Name~{ratio:.2f}"
        elif proof == "Name": proof = "Name(ohneMadWorld)"
        rows.append((a, target, name, proof))
    twice = [t for t, n in collections.Counter(r[1] for r in rows).items() if n > 1]
    with open(out / "natives_map.txt", "w") as f:
        f.write("# Mario Kart Wii PAL -> Zack & Wiki PAL, Name, Beleg. Erzeugt von tools/match_sdk.py\n")
        for r in rows: f.write("%08X %08X %s %s\n" % r)
        for r in missing: f.write("%08X -------- %s fehlt\n" % r)
    print(len(rows), "zugeordnet", dict(collections.Counter(re.sub(r"[\d.]+", "", r[3]) for r in rows)), len(missing), "ohne Gegenstueck")
    print("Widerspruch:", *["%08X %s Code %08X (%s) Name %s" % (a, n, c[0], c[1], [f"{x:08X}" for x in s]) for a, n, c, s in clash], sep="\n  ")
    print("doppelte Ziele:", [("%08X" % t, [r[2] for r in rows if r[1] == t]) for t in twice])
    # Variablen: gleicher Code greift an gleicher Stelle auf das Gegenstueck zu
    votes = collections.defaultdict(collections.Counter)
    for f, (g, _) in aligned.items():
        for (k, x), (l, y) in zip(mad.scan(f)[1], zack.scan(g)[1]):
            if k == l: votes[x][y] += 1
    with open(out / "vorschlag_daten.txt", "w") as f:
        for x in sorted(votes): f.write("%08X %s\n" % (x, " ".join("%08X:%d" % v for v in votes[x].most_common(3))))
    print(len(votes), "Variablen,", sum(len(v) > 1 for v in votes.values()), "nicht eindeutig;", len(aligned), "Funktionen mit gleichem Code")


if __name__ == "__main__":
    if len(sys.argv) != 3: sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
