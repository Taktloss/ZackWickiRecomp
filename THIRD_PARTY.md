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

| Projekt | Commit | Lizenz | Nutzung |
|---|---|---|---|
| patchzyy/Wiicompiled | `c097908` | GPL-3.0 | Basis, in `engine/wiicompiled/` |
| darkuni/zak-wiki-recomp | `4a1fee9` | MIT, Copyright (c) 2026 darkuni | SDK-Namen in `projects/rtzp08/sdk_map.txt`, Notizen; `src/gen` nicht übernommen |
| encounter/nod | `ebd80ca` | MIT/Apache-2.0 | `nodtool` liest die Standardformate, nur lokal |
| mstorsjo/llvm-mingw | `20260616` | Apache-2.0 mit LLVM-Ausnahme u. a. | Compiler der Windows-Fassung, nur lokal; Lizenztexte für ein Paket in M9 noch prüfen |
| encounter/dawn (Windows) | `v20260807.225922` | BSD-3-Clause | Grafikbibliothek der Windows-Fassung, nur lokal; mitgelieferte `dxcompiler.dll`/`dxil.dll` für M9 noch prüfen |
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
