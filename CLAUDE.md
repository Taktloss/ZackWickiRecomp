# Zack & Wiki Recomp

Native PC-Version von Zack & Wiki: Quest for Barbaros' Treasure (Wii, Europa, `RTZP08` Rev 0) per statischer Rekompilierung.
Plan und Reihenfolge: `PLAN.md`. Stand: `STATUS.md`. Vorlage ist `~/Projects/MadWorldRecomp` (dort nichts ändern).

## Regeln
- Skill `wii-recomp` bei jeder Aufgabe laden, `fehlerfaelle.md` zuerst lesen. Neue allgemeine Befunde dort nachtragen.
- Nichts behaupten, was nicht geprüft ist. "Kompiliert" heißt nicht "läuft".
- Nie ins Repo: Disc, extrahierte Dateien, Texturen, Schlüssel, übersetzter Spielcode.
  `tools/check_repo.py` prüft das vor jedem Commit (`--install` richtet den Hook ein). Neue Binärdateien der Engine
  nur nach Prüfung in `tools/erlaubte_binaerdateien.sha1` eintragen.
- Übersetzten Code nie von Hand ändern. Übersetzer, Konfiguration oder Hooks anpassen.
- Jeder Stub loggt sich und steht in `STUBS.md`.
- Nach drei erfolglosen Versuchen stoppen und Befunde aufschreiben.
- Code ohne klare Lizenz nicht kopieren. Fremdes in `THIRD_PARTY.md` eintragen.
- Der nächste Meilenstein beginnt erst nach Abnahme durch den Prüfer (`.claude/agents/pruefer.md`) und dem OK des Nutzers.
- Rechenlast begrenzen: Bauen und Testen auf höchstens 4 Kernen (`taskset -c 0-3 nice -n 15 …`).
- US-Adressen (darkuni) nie ungeprüft für Europa verwenden.

## Aufbau
- `engine/wiicompiled/`: Übersetzer (C#) und Laufzeit (C++20), Kopie aus MadWorldRecomp `78174c2` mit eigenen Änderungen
- `projects/rtzp08/`: Konfiguration, Ausnahmen der Funktionsliste, Symbolabgleich USA → Europa (`sdk_map.txt`)
- `patches/aurora/`: eigene Änderungen an Aurora
- `tools/`: eigene Werkzeuge
- `ref/`, `work/`: nur lokal (fremde Repos, Disc-Inhalt, Ausgaben)

## Befehle
```bash
(cd ref/nod && cargo build --release -p nodtool)      # einmalig, ref/nod = encounter/nod ebd80ca
python3 tools/disc.py <eigene Disc> work/disc         # jedes Format, prüft die Fassung
mkdir -p work/dtk && touch work/dtk/symbols.txt work/dtk/splits.txt   # einmalig
dtk dol split projects/rtzp08/dtk.yml work/dtk/out    # Funktionsliste, dtk = encounter/decomp-toolkit 3eb7314, hier work/dtk/dtk
python3 tools/make_function_map.py work/dtk/symbols.txt work/disc/sys/main.dol projects/rtzp08/keine_funktionen.txt work/rtzp08/MAP.txt
(cd engine/wiicompiled/translator && dotnet build Translator.sln -c Release)
(cd engine/wiicompiled/translator && dotnet test tests/Translator.Tests/Translator.Tests.csproj -c Release --no-build)   # etwa 1 min
dotnet engine/wiicompiled/translator/src/Translator.Cli/bin/Release/net8.0/Translator.Cli.dll \
  translate-recursive 0x8000403C --project projects/rtzp08/recomp.yml --prune-stale
python3 tools/check_jump_tables.py work/disc/sys/main.dol work/rtzp08/MAP.txt work/rtzp08/generated/functions
python3 tools/compile_translated.py work/rtzp08 4     # alles kompilieren, etwa 4 min
python3 tools/check_wide_paired.py work/disc/sys/main.dol work/rtzp08/MAP.txt
python3 tools/cputest/run.py work/cputest             # CPU-Vergleich mit Dolphin und qemu
python3 -m unittest discover tools/tests              # Gegentests der Werkzeuge
python3 tools/formattest.py <andere Wii-Disc> <Zack & Wiki NKit> work/disc_dolphin/DATA work/formate
python3 tools/map_us_eu.py ref/zak-wiki-recomp/config/symbols.txt work/dtk/symbols.txt work/disc/sys/main.dol projects/rtzp08/sdk_map.txt
python3 tools/find_spin_loops.py work/disc/sys/main.dol   # Warteschleifen, die der Compiler entfernen könnte
python3 tools/match_sdk.py ~/Projects/MadWorldRecomp work/sdk   # Zuordnung der Ersatzfunktionen über gleichen Maschinencode
tools/build_game.sh                                   # alles übersetzen und bauen -> work/build-game/WiiCompiled
tools/run_game.sh                                     # spielen
WIICOMPILED_INPUT_SCRIPT="8:A" tools/run_game.sh foto 15 60   # ohne Fenster, Bilder in work/run/bild_SEK.png, Protokoll work/test/lauf.log
tools/build_and_photo.sh 5 10                         # bauen, starten, Bilder, Protokollauszug
WIICOMPILED_INPUT_SCRIPT="4:A" tools/flicker.sh 22  # dichte Bildfolge auf Flackern prüfen
SPIELSTAND=nand_m3 VORSPULEN=44 TEMPO=4 WIICOMPILED_INPUT_SCRIPT="46:ROOM=0200" tools/run_game.sh foto 60   # vorspulen; Stufensprung (hex Gebiet, Nummer), wirkt erst in einer laufenden Stufe
WIICOMPILED_SHADER_WAIT= tools/run_game.sh foto 60   # Testlauf mit Setup-Menü vor dem Spielstart (sonst übersprungen)
tools/test_setup_menu.sh                              # Bedienung des Setup-Menüs und Regeln der Erklärbilder ohne Spiel, wenige Sekunden
tools/test_setup_menu.sh bilder                       # dazu Bilder beider Designs und der Erklärbilder nach work/navtest/bild
tools/test_zwischenbilder.sh                          # Aurora-Tests der Zwischenbilder, ohne Spiel
python3 tools/zeigerpruefung.py work/test_NAME        # offener Testlauf: Maus gegen gezeichneten Zeiger
./einrichten.sh <Disc>                                # alles auf einem fremden Rechner: prüfen, holen, übersetzen, bauen (README.md)
python3 tools/live.py work/test_NAME ML M=0.4,-0.2 FOTO=x   # offenen Testlauf fernsteuern, Befehle im Dateikopf
python3 tools/live.py work/test_NAME ROOM=0301         # im offenen Lauf in eine Stufe springen, ROOM=FFFF beendet die laufende
python3 tools/hinweise.py                             # Lösungshinweise und Gestenfilme der Disc als Bilder nach work/hinweise
python3 tools/msg.py 'Säge' GER                      # Spieltexte nach Kennung oder Inhalt suchen
WIICOMPILED_TEST_PAD=1 …                              # Test-Gamepad im Programm, Befehle P:, PL=, PR= in tools/live.py
SPIELSTAND=nand_m3 STUFE=0102 tools/dolphin_lauf.sh work/test_dolphin 1500   # Dolphin unsichtbar, eigener Ordner, steuerbar mit tools/live.py; Stufe optional
python3 tools/disc_textures.py                        # alle Texturen der Disc als PNG nach work/texturen (--vergleich: gegen Dumps eines Laufs)
python3 tools/hd_texturen.py                          # HD-Paket nach work/mods/HD-Texturen, etwa 10 min, macht nach Abbruch weiter
MODS=work/mods tools/run_game.sh foto 60              # Testlauf mit Mods (sonst ohne), beim Spielen gilt immer work/mods
tools/paket/linux.sh                                  # AppImage nach work/paket, baut im Container, Voraussetzungen im Dateikopf
tools/paket/windows.sh                                # Windows-ZIP nach work/paket. Beide prüfen selbst, dass kein Spielcode darin ist
tools/paket/test_windows.sh <Disc-Datei> 30           # Erststart des ZIP unter Wine, etwa 3 min, Bilder und lauf.log in work/test_winpaket
python3 tools/paket/test_disc.py work/paket/linux work/formate work/disc work/disctest   # Disc-Leser des Pakets gegen alle Formate
tools/build_windows.sh                                # Windows-Fassung nach work/build-windows, Voraussetzungen im Dateikopf
WIICOMPILED_INPUT_SCRIPT="8:A" tools/run_windows_test.sh 10 25   # Windows-Fassung unter Wine, stumm, Bilder und lauf.log in work/test_win
python3 tools/bildvergleich.py                        # Bild und Tempo gegen Dolphin, Ablauf im Dateikopf
python3 tools/mem.py work/test_NAME 0x80625534 4      # Spielspeicher eines offenen Testlaufs lesen
python3 tools/tonpruefung.py work/test_ton/ton.raw 32000   # Mitschnitt (WIICOMPILED_AUDIO_RECORD=DATEI) auf Lücken prüfen
python3 tools/make_shader_seed.py …                   # Shader-Vorrat aus Testläufen, siehe Dateikopf
tools/stack.sh 8                                      # Aufrufketten nach 8 s
tools/crash_stack.sh 40                               # Aufrufkette bei Speicherverletzung und Absturz
python3 tools/find_mmio.py                            # Funktionen mit Hardwarezugriff ohne Ersatz
python3 tools/refs.py <Adresse|Name>                  # Datenzugriffe und Aufrufe einer Funktion
```

## Ersatzfunktionen (natives)
- Angemeldet wird mit der Adresse von Mario Kart Wii PAL; `guest_versions.inc` übersetzt sie je Region. Nur in Zack & Wiki: `0xE0…` statt `0x80…`.
- Zuordnung: `projects/rtzp08/natives_map.txt` (aus `match_sdk.py`), Variablen `sdk_data.txt`, Ausnahmen `nicht_ersetzen.txt`. `build_game.sh` trägt sie ein.
- Eine unbekannte Spielkennung behandelt der Übersetzer still wie Mario Kart Wii. Kennung deshalb nie ändern, ohne die Region anzulegen.
- Eine neue Ersatzfunktion baut etwa 110 Teile neu (mehrere Minuten): Änderungen sammeln.
- Nebenan läuft oft MadWorldRecomp mit gleichnamigem Programm: Prozesse nie nach Namen beenden.
