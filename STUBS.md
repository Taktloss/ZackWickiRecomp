# Stubs und bewusste Lücken

Jeder Stub soll sich zur Laufzeit melden; wo das noch fehlt, steht "keine".
Die Stubs der übernommenen Laufzeit stehen in `STUBS.md` von MadWorldRecomp. Hierher kommen sie in M2, sobald feststeht, welche das Spiel erreicht.

| Stelle | Was fehlt | Meldung | Betrifft das Spiel |
|---|---|---|---|
| Übersetzer, `mfspr`/`mtspr` | 265 Zugriffe auf Systemregister in 33 Funktionen haben keine Wirkung (Leistungszähler, BAT, L2CR, WPAR, DMA, SRR, SPRG) | keine, nur Kommentar im erzeugten Code | nur Funktionen aus SDK und Debugger (`80289xxx` bis `802CDxxx`); wichtig sind Schreibpuffer (`PPCMtwpar`), Locked-Cache-DMA (`8028BDF0`, `8028BE14`) und `PPCMtdec`: in M2 ersetzen |
| `runtime/src/fpu_helpers.cpp`, `ApplyFpscr` | FPSCR[RN]: gerechnet wird immer mit Rundung zur nächsten Zahl | `[stub] FPSCR[RN]=… requested` | offen, welche Funktionen FPSCR ganz schreiben |
| `bso`/`bns` | der Übersetzer lehnt die Funktion ab | Meldung beim Übersetzen | nein, kommt nicht vor (Maschinencode gezählt) |
| Region `Rtzp08` | fehlt in der Laufzeit (`guest_region.h`), Adresstabelle leer | Übersetzer ersetzt nichts; `compile_translated.py` nennt 60 offene Laufzeitsymbole | ja, erster Schritt in M2 |
