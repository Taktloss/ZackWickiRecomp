#!/usr/bin/env python3
"""Stellt den Paketordner zusammen. Fuer Linux im Baucontainer (tools/paket/linux.sh), fuer Windows direkt (tools/paket/windows.sh).

Aufruf: zusammenstellen.py linux <Bauordner> <Werkzeugordner> <nodtool> <Zielordner>
        zusammenstellen.py windows … <llvm-mingw fuer Linux, mit dem gebaut wurde> <dasselbe fuer Windows>
Ins Paket kommt nur, was Compiler und Linker beim Bau wirklich gelesen haben (aus ihren Abhaengigkeitslisten), und nichts,
was aus der Disc entstanden ist. Den Rest baut tools/paket/einrichtung beim Spieler nach dem hier geschriebenen plan.json.
"""
import hashlib, json, os, re, shlex, shutil, subprocess, sys, tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import schluessel

ROOT = Path.cwd()
RUNTIME = "engine/wiicompiled/runtime"
GAME = ("mkw_base_shared", "mkw_base_registration")                     # nur beim Spieler
GAME_DATA = ("data_sections_init", "guest_symbol_table")                # ebenso, liegt in mkw_game_data


def copy(source, target):
    target = Path(target)
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, target, follow_symlinks=True)
    target.chmod(0o755 if os.access(source, os.X_OK) else 0o644)


def ninja(build, *arguments):
    return subprocess.run(["ninja", "-C", build, "-t", *arguments], check=True, capture_output=True, text=True).stdout


def headers(build):
    """Alle Dateien, die beim Kompilieren der Spielteile gelesen wurden."""
    needed, wanted = set(), False
    for line in ninja(build, "deps").splitlines():
        if line and line[0] != " ":
            wanted = any(name in line.split(":")[0] for name in GAME + GAME_DATA)
        elif wanted and line.strip():
            needed.add(os.path.normpath(os.path.join(build, line.strip())))
    return needed


def real(path):
    """/lib ist im Container ein Verweis auf /usr/lib, im Paket gibt es beide Namen."""
    return Path(os.path.realpath(path))


def linux_tools(build, target):
    """Compiler, Kopfdateien und Bibliotheken fuer Linux. Liefert (Schalter fuer alle Aufrufe)."""
    system = target / "system"
    for name in sorted(headers(build)):
        if name.startswith("/llvm/"): copy(name, target / name[1:])
        elif name.startswith("/usr/"): copy(name, system / name[1:])
        else: expect(name, build)
    # Pfade behalten, die Linkerskripte nennen sie so
    read = Path(build, "CMakeFiles/WiiCompiled.dir/link.d").read_text().replace("\\\n", " ").split()
    for name in sorted({item.rstrip(":") for item in read if item.startswith(("/usr/", "/lib"))}): copy(real(name), system / name[1:])
    gcc = "usr/lib/gcc/x86_64-linux-gnu/13"
    copy(f"/{gcc}/crtbegin.o", system / gcc / "crtbegin.o")  # daran erkennt Clang den Ordner

    for name in ("clang-23", "lld"): copy(f"/llvm/bin/{name}", target / "llvm/bin" / name)
    for link, name in (("clang", "clang-23"), ("clang++", "clang-23"), ("ld.lld", "lld")): (target / "llvm/bin" / link).symlink_to(name)
    for name in ("libLLVM.so.23.1", "libclang-cpp.so.23.1"): copy(f"/llvm/lib/{name}", target / "llvm/lib" / name)
    copy("/llvm/LICENSE.TXT", target / "lizenzen/llvm.txt")
    return ["--target=x86_64-unknown-linux-gnu", "--sysroot={S}", "--gcc-install-dir={S}/" + gcc]


def windows_tools(build, target, cross, host):
    """Dasselbe fuer Windows: gebaut wurde mit cross, ins Paket kommt host (gleiche Fassung). Bibliotheken nennt der Linker selbst."""
    cross, host, llvm = str(Path(cross).resolve()), Path(host).resolve(), target / "llvm"
    def place(name):
        """Name in host. Dort liegen die Kopfdateien eine Ebene hoeher."""
        part = os.path.relpath(name, cross)
        prefix = "x86_64-w64-mingw32/include/"
        return "include/" + part[len(prefix):] if part.startswith(prefix) else part
    needed = set()
    for name in headers(build):
        if name.startswith(cross): needed.add(place(name))
        else: expect(name, build)
    link = [w for w in shlex.split(link_command(build)) if not w.startswith(("-Wl,--out-implib", "--rsp-quoting"))]
    with tempfile.TemporaryDirectory() as folder:
        link[link.index("-o") + 1] = folder + "/x.exe"
        done = subprocess.run([*link, "-Wl,--verbose"], cwd=build, check=True, capture_output=True, text=True)
    for name in re.findall(r"Reading (\S+?)(?:\(|$)", done.stdout + done.stderr, re.M):
        if name.startswith(cross): needed.add(place(name))
    for name in sorted(needed): copy(host / name, llvm / name)
    copy(host / "bin/clang-23.exe", llvm / "bin/clang++.exe")
    for name in ("ld.lld.exe", "libLLVM-23.dll", "libclang-cpp.dll", "libc++.dll", "libunwind.dll"): copy(host / "bin" / name, llvm / "bin" / name)
    copy(host / "LICENSE.TXT", target / "lizenzen/llvm-mingw.txt")
    return ["--target=x86_64-w64-mingw32", "-rtlib=compiler-rt", "-unwindlib=libunwind", "-stdlib=libc++", "-fuse-ld=lld"]


def expect(name, build):
    """Andere gelesene Dateien muessen eigene oder erzeugte sein, sonst fehlt im Paket etwas"""
    if not name.startswith((str(ROOT / RUNTIME / "include"), str(ROOT / "work/rtzp08/generated"), build)):
        raise SystemExit(f"Unerwartete Datei beim Bau der Spielteile: {name}")


def link_command(build):
    command = next(c for c in json.loads(ninja(build, "compdb")) if c["output"].split()[0] in ("WiiCompiled", "WiiCompiled.exe") and "clang" in c["command"])
    return next(part for part in command["command"].split("&&") if "clang++" in part)


def main(system, build, tools, nodtool, target, *llvm):
    build, target, windows = str(Path(build).resolve()), Path(target), system == "windows"
    exe = ".exe" if windows else ""
    if target.exists(): shutil.rmtree(target)
    base = windows_tools(build, target, *llvm) if windows else linux_tools(build, target)

    # Bindebefehl: Spielteile durch Platzhalter ersetzen, alles andere kommt fertig ins Paket
    commands = json.loads(ninja(build, "compdb"))
    words = shlex.split(link_command(build))
    binding, seen, skip = list(base), {}, False
    for word in words[1:]:
        if skip: skip = False; continue
        if word == "-o": skip = True; continue
        if word == "-Xlinker" or word.startswith(("--dependency-file", "-Wl,-rpath", "--pdb", "--rsp-quoting", "-Wl,--out-implib", "-I", "-ffile-prefix-map")): continue
        if word.endswith((".o", ".a", ".obj", ".res", ".lib")) and not word.startswith("-"):
            group = next((g for g in GAME if g in word), None)
            if group == "mkw_base_shared": placeholder = "{G:base_common}"
            elif group: placeholder = "{G:base_dispatch}" if "dispatch" in word else "{G:base_registration}"
            elif any(name in word for name in GAME_DATA): placeholder = "{G:%s}" % re.search(r"(data_sections_init\.cpp|data_sections_init_blobs|guest_symbol_table)", word)[1]
            else:
                source = os.path.normpath(os.path.join(build, word))
                if source not in seen:
                    seen[source] = f"lib/{len(seen):03d}_{Path(source).name}"
                    copy(source, target / seen[source])
                placeholder = "{P}/" + seen[source]
            if placeholder.startswith("{G:") and placeholder in binding: continue
            binding.append(placeholder)
        else: binding.append(word)

    # Uebersetzungsbefehle der Spielteile: nur Schalter, keine Pfade dieses Rechners
    def flags(marker):
        command = next(c for c in commands if marker in c["output"] and c["output"].endswith((".cpp.o", ".cpp.obj")))
        kept = []
        words = iter(shlex.split(command["command"])[1:])
        for word in words:
            if word == "-mllvm": kept += [word, next(words)]
            elif word.startswith(("-D", "-O", "-f", "-std", "-m", "-w", "-pipe")) and not word.startswith(("-DAURORA", "-DIMGUI", "-DCRYPTOPP", "-ffile-prefix-map")) and word not in ("-MD", "-MT", "-MF"):
                kept.append(word)
        return [*base, *kept, "-w", *(f"-I{RUNTIME}/{d}" for d in ("include", "src", ".."))]
    parts = flags("mkw_base_shared.dir")
    header = f"{RUNTIME}/include/guest_abi/guest_abi_pch.h"
    plan = {
        "Vorkopf": [*parts, "-fpch-instantiate-templates", "-x", "c++-header", header],
        "Teile": [*parts, "-include-pch", "work/teile/vorkopf.pch"],
        "Daten": [*flags("data_sections_init.cpp"), "-Iwork/rtzp08"],
        "Binden": binding,
    }

    # Quellen, die der Uebersetzer liest
    for name in subprocess.run(["git", "-c", f"safe.directory={ROOT}", "ls-files", f"{RUNTIME}/src", f"{RUNTIME}/include", "projects/rtzp08"],
                               check=True, capture_output=True, text=True).stdout.splitlines():
        copy(name, target / "quellen" / name)
    copy("work/rtzp08/MAP.txt", target / "quellen/work/rtzp08/MAP.txt")

    for name in ("dsp_coef.bin", "initial_pipeline_cache.db", *([] if windows else ["cacert.pem"])): copy(f"{build}/{name}", target / "beilagen" / name)
    shutil.copytree(f"{build}/wii_bootstrap", target / "beilagen/wii_bootstrap")
    shutil.copytree(tools, target / "werkzeug")
    copy("tools/paket/texte.tsv", target / "werkzeug/texte.tsv")
    tool = target / f"werkzeug/nodtool{exe}"
    tool.write_bytes(schluessel.strip(Path(nodtool).read_bytes())); tool.chmod(0o755)   # ohne die Wii-Schluessel
    if windows:
        # ohne dxcompiler.dll und dxil.dll: letztere gehoert Microsoft, und Dawn nimmt sonst den Compiler aus Windows
        for name in ("SDL3.dll", "webgpu_dawn.dll"): copy(f"{build}/{name}", target / "beilagen" / name)
        copy(f"{build}/SDL3.dll", target / "SDL3.dll")
        copy("work/paket/starter-win/start.exe", target / "ZackWiki.exe")
    else: copy("work/paket/starter/start", target / "start")

    digest = hashlib.sha256(json.dumps(plan, sort_keys=True).encode())
    for path in sorted(p for p in target.rglob("*") if p.is_file() and not p.is_symlink()):
        digest.update(str(path.relative_to(target)).encode() + hashlib.sha256(path.read_bytes()).digest())
    (target / "plan.json").write_text(json.dumps({"Fassung": digest.hexdigest()[:16], **plan}, indent=1) + "\n")


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]) if len(sys.argv) == {"linux": 6, "windows": 8}.get(sys.argv[1] if len(sys.argv) > 1 else "") else __doc__)
