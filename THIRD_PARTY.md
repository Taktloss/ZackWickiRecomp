# Fremde Quellen

`engine/wiicompiled/` ist eine Kopie aus MadWorldRecomp (`78174c2`), dort aus Wiicompiled `c097908` (GPL-3.0) entstanden.
Lizenztexte und Hinweise liegen im Ordner. `patches/aurora/` enthält kurze Aurora-Ausschnitte (MIT).
`ref/` liegt nur lokal und ist in `.gitignore`.

Bildfilter in `runtime/src/present_filter.cpp` (aus MadWorldRecomp): SMAA 1x (Jimenez u. a., MIT) nach WGSL übertragen, die beiden Tabellen
unverändert in `runtime/third_party/smaa`, Lizenztext in `engine/wiicompiled/licenses/SMAA.txt`. FSR 1 (AMD, EASU und RCAS, MIT) ohne Vorlage
neu in WGSL geschrieben, Lizenztext in `engine/wiicompiled/licenses/FSR1.txt`.
Schrift im Setup-Menü: Roboto 3.009 (The Roboto Project Authors, OFL-1.1), auf lateinische Zeichen verkleinert in
`runtime/src/setup_menu_fonts.inc`, Lizenztext in `engine/wiicompiled/licenses/Roboto-OFL.txt`.
Schriften im Piratenlook: Noto Serif 2.015, Condensed Black und SemiBold (The Noto Project Authors, OFL-1.1), ebenso verkleinert in derselben Datei,
Lizenztext in `engine/wiicompiled/licenses/NotoSerif-OFL.txt`.

Die Lizenztexte aller Teile sammelt `tools/paket/lizenzen.py` in den Ordner `lizenzen` jedes Pakets.
Die Visual-C++-Laufzeit von Microsoft liegt nicht bei, das Startfenster meldet, wenn sie fehlt.

| Projekt | Commit | Lizenz | Nutzung |
|---|---|---|---|
| patchzyy/Wiicompiled | `c097908` | GPL-3.0 | Basis, in `engine/wiicompiled/` |
| darkuni/zak-wiki-recomp | `4a1fee9` | MIT, Copyright (c) 2026 darkuni | SDK-Namen in `projects/rtzp08/sdk_map.txt`, Notizen; `src/gen` nicht übernommen |
| encounter/nod | `ebd80ca`, Windows: `v2.0.0-alpha.12` | MIT/Apache-2.0 | `nodtool` liest die Standardformate, liegt den Paketen bei, dort ohne die Wii-Schlüssel (`tools/paket/schluessel.py`) |
| mstorsjo/llvm-mingw | `20260616`, Pakete: `20261006` (LLVM 23.1.3) | Apache-2.0 mit LLVM-Ausnahme, mingw-w64: ZPL u. a. | Compiler; Clang, LLD, Kopfdateien und Bibliotheken verkleinert in den Paketen |
| encounter/dawn (Windows) | `v20260807.225922` | BSD-3-Clause | Grafikbibliothek, `webgpu_dawn.dll` im Windows-Paket. Mitgelieferte `dxcompiler.dll` und `dxil.dll` (Microsoft) kommen **nicht** ins Paket |
| .NET Laufzeit | 9.0.21 | MIT | Einrichtung und Übersetzer in den Paketen |
| YamlDotNet | siehe Übersetzer | MIT | in der Einrichtung |
| glibc 2.35, libstdc++ 13, Linux-Kopfdateien | Ubuntu 22.04 | LGPL-2.1, GPL-3.0 mit Ausnahme, GPL-2.0 mit Ausnahme | nur zum Binden auf dem Rechner des Spielers, im Linux-Paket |
| AppImage type2-runtime | sha256 `2fca8b44…` | MIT, darin squashfuse (BSD) und libfuse (LGPL-2.1) | Kopf des AppImage |
| Tomlyn | `2.10.1` | BSD-2-Clause | liest TOML im Übersetzer, `Tomlyn.dll` liegt den Paketen bei |
| Mozilla-Stammzertifikate (`cacert.pem` von curl.se) | Stand 13.08.2026 | MPL-2.0 | Laufzeit, liegt dem Linux-Paket bei |
| encounter/decomp-toolkit | `3eb7314` | MIT/Apache-2.0 | Funktionsliste, nur lokal |
| Upscaler (Flatpak `io.gitlab.theevilskeleton.Upscaler`) mit upscayl-ncnn und Modell realesrgan-x4plus-anime (Real-ESRGAN) | vom Nutzer installiert | GPL-3.0, AGPL-3.0, BSD-3-Clause laut Projekten | nur als fremdes Programm aufgerufen (`tools/hd_texturen.py`), nichts davon im Repo |

MIT-Text zu darkuni/zak-wiki-recomp:

MIT License

Copyright (c) 2026 darkuni

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
