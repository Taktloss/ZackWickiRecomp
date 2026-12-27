# Stubs und bewusste Lücken

Jeder Stub soll sich zur Laufzeit melden; wo das noch fehlt, steht "keine".
Weitere Stubs der übernommenen Laufzeit stehen in `STUBS.md` von MadWorldRecomp; hier stehen die, die Zack & Wiki bis zum Titel erreicht.

| Stelle | Was fehlt | Meldung | Betrifft das Spiel |
|---|---|---|---|
| Übersetzer, `mfspr`/`mtspr` | 265 Zugriffe auf Systemregister in 33 Funktionen haben keine Wirkung (Leistungszähler, BAT, L2CR, WPAR, DMA, SRR, SPRG) | keine, nur Kommentar im erzeugten Code | nur Funktionen aus SDK und Debugger (`80289xxx` bis `802CDxxx`); wichtig sind Schreibpuffer (`PPCMtwpar`), Locked-Cache-DMA (`8028BDF0`, `8028BE14`) und `PPCMtdec`: sind in M2 ersetzt |
| `runtime/src/fpu_helpers.cpp`, `ApplyFpscr` | FPSCR[RN]: gerechnet wird immer mit Rundung zur nächsten Zahl | `[stub] FPSCR[RN]=… requested` | offen, welche Funktionen FPSCR ganz schreiben |
| `bso`/`bns` | der Übersetzer lehnt die Funktion ab | Meldung beim Übersetzen | nein, kommt nicht vor (Maschinencode gezählt) |
| `gx_fatal_stubs.cpp`, `GXPoke…` (8) und `GXSetBreakPtCallback` | ohne Wirkung | `[gx] … called (stubbed, no effect)` | nein: kein direkter Zugriff der CPU auf den Bildspeicher im Code; Haltepunkte nur beim Beenden gelöscht |
| `os_init.cpp`, `__OSReadROM` | kein Boot-ROM, liest Nullen | `[os] __OSReadROM (stubbed)` | ja: keine Systemschrift, das Spiel schaltet diese Textausgabe ab |
| `gx_stubs.cpp`, `GXSetDrawSync`/`GXReadDrawSync` | Etikett gilt sofort als erreicht, der Interrupt kommt nicht | `[gx] GXSetDrawSync (stubbed)` | ja, unkritisch: Das Spiel tauscht die Bildpuffer dann selbst (`8024D660`) |
| `vi.cpp`, `VIGetDTVStatus` | immer 0, kein Komponentenkabel | `[vi] VIGetDTVStatus (stubbed)` | bisher nicht erreicht: `8027A0D0` fragt vorher `802D6FBC` ab (vermutlich Progressive Scan) und ruft nur bei Antwort 1 weiter |
| EXI (`EXIImm`, `EXIDma`, `EXISync` …), `SIInit`, Leistungszähler, HID, Speicherschutz | ohne Wirkung | `[os] … called (stubbed)` | beim Start, ohne sichtbare Folge |
| `__init_hardware`, `PPCDisableSpeculation` | ohne Wirkung | `[os] … called (stubbed)` | nein: stellt nur Prozessorregister ein |
| `OSExceptionInit`, `__OSInterruptInit` | keine Ausnahmevektoren; Unterbrechungen stellt die Laufzeit selbst zu | `[os] OSExceptionInit: skipped …`, `[os] OSInterruptInit: skipped …` | nein |
| echte Fernbedienung, Lautsprecher | kommt Bluetooth nicht nach (mehr als 8 wartende Pakete), fallen Tondaten weg | `[hle] Wii Remote: speaker sounds play on the remote` beim ersten Ton, das Wegfallen selbst ohne Meldung | ja: mit echter Fernbedienung nicht getestet |
| `PPCMtdec` | kein Zähler im Prozessor, fällige Wecker werden beim Aufruf zugestellt | `[os] PPCMtdec: no decrementer …` | ja, Ersatz mit gleicher Wirkung |
| `music_attenuation.cpp`, nur Windows ohne C++/WinRT | andere Musikprogramme werden nicht erkannt | `[audio] watching other players (stubbed)` | nein: Das Leiserstellen kennt nur Mario Kart Wii (`809C2898` ohne Entsprechung) |
