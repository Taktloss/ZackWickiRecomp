#!/usr/bin/env python3
"""CPU-Pruefung: derselbe Maschinencode in Dolphin, qemu und durch den Uebersetzer, bitgenau verglichen.

Aufruf: run.py <Arbeitsordner> [--ohne-dolphin]
Braucht: clang, lld, dotnet, qemu-ppc-static; fuer Dolphin das Flatpak und Xvfb (eigener Datenordner).
"""
import collections
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(HERE))
import generate  # noqa: E402

RUNTIME = ROOT / "engine/wiicompiled/runtime"
CLI = ROOT / "engine/wiicompiled/translator/src/Translator.Cli/bin/Release/net8.0/Translator.Cli.dll"
FLAGS = ["-std=c++20", "-O2", "-march=x86-64-v3", "-fno-fast-math", "-ffp-contract=off", "-fdenormal-fp-math=dynamic",
         "-fno-slp-vectorize", "-w"]
DOLPHIN = "org.DolphinEmu.dolphin-emu"


def run_translated(out, index):
    shutil.rmtree(out / "generated", ignore_errors=True)
    log = subprocess.run(["dotnet", str(CLI), "translate-recursive", hex(generate.CODE), "--project", str(out / "recomp.yml")],
                         capture_output=True, text=True, cwd=out)
    (out / "translate.log").write_text(log.stdout + log.stderr)
    if log.returncode or "skipped map entry" in log.stdout:
        sys.exit("Uebersetzung unvollstaendig, siehe translate.log")
    build = out / "build"
    shutil.rmtree(build, ignore_errors=True)
    build.mkdir()
    functions = sorted((out / "generated/functions").glob("func_*.cpp"))
    sources = [HERE / "host.cpp", RUNTIME / "src/ppc_helpers.cpp", RUNTIME / "src/ppc_quantized.cpp", RUNTIME / "src/fpu_helpers.cpp"]
    for start in range(0, len(functions), 130):
        sources.append(build / f"batch{start:05d}.cpp")
        sources[-1].write_text("".join(f'#include "{f}"\n' for f in functions[start:start + 130]))
    include = [f"-I{p}" for p in (RUNTIME / "include", RUNTIME / "include/guest_abi", RUNTIME / "include/isa", out / "generated", out)]

    def compile_one(source):
        target = build / (source.stem + ".o")
        subprocess.run(["clang++", *FLAGS, *include, "-c", str(source), "-o", str(target)], check=True)
        return str(target)
    with ThreadPoolExecutor(8) as pool:
        objects = list(pool.map(compile_one, sources))
    subprocess.run(["clang++", *objects, "-o", str(out / "host")], check=True)
    return subprocess.run([str(out / "host"), str(out), hex(generate.DATA), hex(index), hex(generate.OUT)],
                          stdout=subprocess.PIPE, check=True).stdout


def run_qemu(out):
    return subprocess.run(["qemu-ppc-static", "-cpu", "750cl", str(out / "test.elf")], stdout=subprocess.PIPE, check=True).stdout


def run_dolphin(out):
    user = out / "dolphin"
    shutil.rmtree(user, ignore_errors=True)
    (user / "Config").mkdir(parents=True)
    (user / "Config/Dolphin.ini").write_text(
        "[Core]\nCPUCore = 0\nGFXBackend = Null\nCPUThread = False\nEmulationSpeed = 0\n[DSP]\nBackend = No Audio Output\n"
        "[Interface]\nUsePanicHandlers = False\nConfirmStop = False\n[Analytics]\nEnabled = False\nPermissionAsked = True\n"
        "[AutoUpdate]\nUpdateTrack = \n")
    (user / "Config/Logger.ini").write_text("[Options]\nVerbosity = 1\nWriteToFile = True\n[Logs]\nOSREPORT = True\n")
    read_end, write_end = os.pipe()
    screen = subprocess.Popen(["Xvfb", "-displayfd", str(write_end), "-screen", "0", "800x600x24", "-nolisten", "tcp"],
                              pass_fds=[write_end], stderr=subprocess.DEVNULL)
    os.close(write_end)
    emulator, log = None, user / "Logs/dolphin.log"
    try:
        display = ":" + os.read(read_end, 16).decode().strip()
        emulator = subprocess.Popen(
            ["flatpak", "run", "--die-with-parent", f"--filesystem={user}", f"--filesystem={out}:ro", "--nosocket=wayland", "--unshare=network",
             DOLPHIN, "-u", str(user), "-b", "-e", str(out / "test.dol")],
            env={**os.environ, "DISPLAY": display}, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        deadline = time.time() + 90
        while time.time() < deadline:
            time.sleep(0.5)
            if log.exists() and b"e0d0e0d0e0d0e0d0" in log.read_bytes()[-400:]:
                break
        else:
            sys.exit("Dolphin wurde nicht fertig")
    finally:
        # Nur die eigene Instanz beenden: erkennbar am eigenen Datenordner.
        subprocess.run(["pkill", "-f", f"dolphin-emu -u {user}"])
        if emulator: emulator.wait(20)
        screen.terminate()
        screen.wait(10)
    rows = re.findall(rb"([0-9a-f]{128});;;", log.read_bytes())
    return bytes.fromhex(b"".join(rows).decode())


# --- Zugelassene Abweichungen ------------------------------------------------------------------
# Jede Regel ist eng gefasst, wird gezaehlt und ausgegeben. Alles andere ist ein Fehler.
RULES = {
    "NaN-Bits": "Beide Seiten liefern NaN, nur Vorzeichen, Nutzbits oder Signalbit unterscheiden sich",
    "NaN quantisiert": "psq_st in ein Ganzzahlformat mit NaN: wir saettigen (Gekko-Handbuch 2.3.4), Dolphin schreibt 0",
    "fctiw oben": "fctiw/fctiwz: oberes Wort ist in der Architektur undefiniert, unteres Wort gleich",
    "addme/subfme": "Dolphins Interpreter verliert den Uebertrag von b+CA; qemu rechnet wie wir",
    "fmsubs": "Dolphin rundet das Zwischenergebnis eines winzigen Produkts weg; qemu rechnet wie wir",
    "Dolphin wie wir": "qemu bildet Gekko-Eigenheiten nicht nach (Schaetzwerte, 25-Bit-Faktor, Division durch 0)",
    "NI subnormal": "NI=1 und subnormale Eingabe: jeder Ergebniswert ist genau der von Dolphin mit dieser Eingabe oder mit 0 an ihrer Stelle; Hardware ungeprueft",
    "NI Rundung": "NI=1, Ergebnis genau auf der kleinsten normalen Zahl: wir liefern 0; Hardware ungeprueft",
}


def words(data):
    return struct.unpack(f">{len(data) // 4}I", data)


def doubles(data):
    return struct.unpack(f">{len(data) // 8}Q", data)


def nan32(v): return v & 0x7FFFFFFF > 0x7F800000


def nan64(v): return v & (1 << 63) - 1 > 0x7FF << 52


def same_but_nan(kind, a, b):
    """Gleich bis auf die Bits von NaN; Woerter ausserhalb der Gleitkommaergebnisse muessen exakt stimmen."""
    if kind in ("f64", "f32", "f64x6"):
        size, view, nan = (48 if kind == "f64x6" else 8), doubles, nan64
    elif kind in ("pair", "pair6", "mix", "store", "raw"):
        size, view, nan = {"pair": 64, "pair6": 48, "mix": 48}.get(kind, 8), words, nan32
    else:
        return False
    return a[size:] == b[size:] and all(x == y or nan(x) and nan(y) for x, y in zip(view(a[:size]), view(b[:size])))


def only_nan_lanes_differ(name, row, reference, ours):
    """psq_st*: Abweichen darf nur die Spur, deren Eingabe NaN ist; Rest und Rueckschreibadresse muessen stimmen."""
    size = 1 if re.search(r"_[us]8_", name) else 2
    lanes = [i for i, value in enumerate(words(row)[:2]) if nan32(value)]
    differ = {at // size for at in range(len(ours)) if reference[at] != ours[at]}
    return bool(lanes) and differ <= set(lanes)


def excuse(against, test, mode, row, reference, ours, other, twin):
    kind, name = test["kind"], test["name"]
    if same_but_nan(kind, reference, ours): return "NaN-Bits"
    if name.startswith(("psq_st_", "psq_stu_", "psq_stx_", "psq_stux_")) and "_f32_" not in name and \
            only_nan_lanes_differ(name, row, reference, ours): return "NaN quantisiert"
    if name.startswith(("fctiw/", "fctiwz/")) and reference[4:] == ours[4:]: return "fctiw oben"
    if other is not None and (other == ours or same_but_nan(kind, other, ours)):
        if against == "qemu":
            if kind in ("f64", "f32", "f64x6") or "divw" in name: return "Dolphin wie wir"
        elif test["carry"]: return "addme/subfme"
        elif name.startswith(("fmsubs/", "fnmsubs/")): return "fmsubs"
    if mode == 1:
        # Je Ergebniswert: Kopierbefehle reichen die subnormale Zahl unveraendert durch, Rechnen und Vergleichen nicht.
        size = 8 if kind in ("f64", "f32", "f64x6") else 4
        if twin is not None and all(
                (part := ours[at:at + size]) in (reference[at:at + size], twin[at:at + size]) or
                any(same_but_nan(kind, whole[:at] + part + whole[at + size:], whole) for whole in (reference, twin))
                for at in range(0, len(ours), size)): return "NI subnormal"
        if kind in ("f64", "f32") and reference[8:] == ours[8:]:
            a, b = doubles(reference[:8])[0], doubles(ours[:8])[0]
            if a ^ b == 0x3810000000000000 and b << 1 & (1 << 64) - 1 == 0: return "NI Rundung"
    return None


def compare(name, reference, ours, tests, select, rows_of, second=None):
    bad, checked, position, allowed = collections.OrderedDict(), 0, 0, collections.Counter()
    for test in tests:
        for mode in range(test["modes"]):
            block = position
            for row in range(test["count"]):
                at, position = position, position + generate.RECORD
                if not select(test, mode): continue
                checked += 1
                a, b = reference[at:at + generate.RECORD], ours[at:at + generate.RECORD]
                if a == b: continue
                other = second[at:at + generate.RECORD] if second and test["qemu"] and mode == 0 else None
                source = rows_of(test, row)
                at = block + test["twins"][row] * generate.RECORD
                twin = reference[at:at + generate.RECORD] if test["twins"][row] != row else None
                rule = excuse(name, test, mode, source, a, b, other, twin)
                if rule: allowed[rule] += 1
                else: bad.setdefault((test["name"], mode), []).append((source, a, b))
    failures = sum(map(len, bad.values()))
    print(f"\n{name}: {checked} Ergebnisse verglichen, {checked - failures - sum(allowed.values())} bitgleich, "
          f"{sum(allowed.values())} zugelassene Abweichungen, {failures} FEHLER in {len(bad)} Tests")
    for rule, count in allowed.most_common(): print(f"  zugelassen {count:6}  {rule}: {RULES[rule]}")
    for (test, mode), cases in list(bad.items())[:60]:
        source, a, b = cases[0]
        differing = [i for i in range(16) if a[i * 4:i * 4 + 4] != b[i * 4:i * 4 + 4]]
        print(f"  FEHLER {test} NI={mode}: {len(cases)}x, z. B. Eingabe {source.hex(' ', 4)}")
        print("     " + "  ".join(f"Wort {i}: soll {a[i*4:i*4+4].hex()} ist {b[i*4:i*4+4].hex()}" for i in differing[:4]))
    return bad


def main(out, with_dolphin):
    generate.main(out)
    tests, blob = json.loads((out / "tests.json").read_text()), (out / "data.bin").read_bytes()
    index = generate.DATA + len(blob) - 4 - 24 * len(tests)
    with ThreadPoolExecutor(3) as pool:
        jobs = {"ist": pool.submit(run_translated, out, index), "qemu": pool.submit(run_qemu, out)}
        if with_dolphin: jobs["dolphin"] = pool.submit(run_dolphin, out)
        results = {name: job.result() for name, job in jobs.items()}
    size = sum(t["count"] * t["modes"] for t in tests) * generate.RECORD
    for name, data in results.items():
        (out / f"{name}.bin").write_bytes(data)
        if len(data) != size: sys.exit(f"{name}: {len(data)} statt {size} Bytes")

    def rows_of(test, row):
        start = test["rows"] - generate.DATA + row * test["stride"]
        return blob[start:start + test["stride"]]
    failed = {}
    if with_dolphin: failed = compare("Dolphin (Interpreter)", results["dolphin"], results["ist"], tests, lambda t, m: True, rows_of, results["qemu"])
    # Ohne Dolphin taugt qemu nur fuer Ganzzahlen als Massstab.
    usable = lambda t, m: t["qemu"] and m == 0 and (with_dolphin or t["kind"] in ("int", "int8") and "divw" not in t["name"])
    failed_qemu = compare("qemu", results["qemu"], results["ist"], tests, usable, rows_of, results.get("dolphin"))
    return 1 if failed or failed_qemu else 0


if __name__ == "__main__":
    options = [a for a in sys.argv[1:] if a.startswith("--")]
    folders = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(folders) != 1 or set(options) - {"--ohne-dolphin"}: sys.exit(__doc__)
    sys.exit(main(Path(folders[0]).resolve(), "--ohne-dolphin" not in options))
