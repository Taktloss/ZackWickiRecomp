# STATUS

**Meilenstein M1:** fertig, Abnahme durch den unabhängigen Prüfer steht aus.
M2 beginnt erst nach dem OK des Nutzers. Das Spiel wurde noch nicht gestartet: "Kompiliert" heißt nicht "läuft".

## Geprüft (selbst ausgeführt, 27.12.2026)
- **Disc:** alle 4.371 Dateien und `main.dol` bytegleich mit dem, was Dolphins `dolphin-tool` aus derselben NKit-Datei entpackt.
  Einzige Unterschiede: Dolphin legt den leeren Ordner `Debug` und `disc/` an
- **Formattest** (`tools/formattest.py`): 10 Lesewege (WBFS, WBFS geteilt, ISO, CISO, GCZ, RVZ, WIA, NKit 1 als GCZ und ISO, Ordner) liefern
  gleiche Hashes, die meisten unter falscher Endung gelesen. 8 Fehlerfälle (fehlendes `.wbf1`, abgeschnittene Dateien, andere Fassung …) werden
  mit Meldung abgelehnt. Standardformate mit der MadWorld-Disc geprüft, NKit 1 mit Zack & Wiki
- **Funktionsliste:** 13.794 Funktionen: 13.780 aus decomp-toolkit, 14 zweite Einsprünge in den 13 von darkuni genannten Doppel-Funktionen
  (eine hat drei Einsprünge). 33 Werte, die wie Codezeiger aussehen, einzeln geprüft (`keine_funktionen.txt`)
- **Übersetzung:** 13.837 Funktionen, keine fehlt, 0 unbekannte Befehle. Die 43 zusätzlichen legt der Übersetzer selbst an
- **Sprungtabellen:** 314 Tabellen mit 5.441 Zielen, alle vollständig übersetzt (`tools/check_jump_tables.py`, liest unabhängig vom Übersetzer)
- **Kompiliert:** alle 13.837 Funktionen (Clang, 277 Bündel, 0 Fehlschläge), keine fehlenden oder doppelten Symbole
- **Übersetzer-Tests:** 1.443 von 1.443. **Gegentests der Werkzeuge:** 49 von 49
- **CPU-Vergleich:** 199.322 Ergebnisse gegen Dolphins Interpreter: 186.970 bitgleich, 12.352 durch benannte Regeln zugelassen, 0 Fehler.
  Gegen qemu (75.008): 73.133 bitgleich, 1.875 zugelassen, 0 Fehler
- Von den 185 Befehlsarten des Spiels fehlen in den CPU-Tests nur 15 Systembefehle (Cache, `rfi`, `sc`, Segmentregister, Traps …), alle im SDK
- Echte Doubles in Paired-Befehlen: keine Leser im Spiel (`tools/check_wide_paired.py`)
- **Symbolabgleich** (`projects/rtzp08/sdk_map.txt`): 2.067 Namen, 320 davon durch decomp-toolkit bestätigt, 0 Widersprüche.
  Die elf Adressen aus `PLAN.md` Abschnitt 6 stimmen

## Behoben
| Fehler | Wirkung |
|---|---|
| Sprungtabelle `80040AD8` (in `800406A0`) nicht aufgelöst: Tabellenadresse steht 195 Befehle davor, gesucht wurde 192 zurück | neun Fälle fehlten ohne Meldung; das Spiel wäre dort abgebrochen |
| Unbekannte Spielkennung galt dem Übersetzer als Mario Kart Wii | Ersatzfunktionen wären an falsche Adressen gebunden worden; jetzt eigene Region `Rtzp08` |

## Vermutet
- 1.747 Namen in `sdk_map.txt` sind nur nach Reihenfolge und Größe zugeordnet. Vor jeder Ersatzfunktion den Code ansehen

## Offen
- Region `Rtzp08` fehlt in der Laufzeit (`guest_region.h`); 60 Laufzeitsymbole liefert erst M2
- Der äußere Disc-Kopf nennt Revision 1, Spielpartition und TMD nennen 0. Ob es eine zweite EU-Fassung gibt, ist nicht geprüft
- `projects/rtzp08/dateien.sha1` beruht auf einer einzigen NKit-Datei. Abweichungen sind deshalb nur eine Warnung
- NFS ist ungetestet (keine echte Datei)
- Mit `--jede-fassung` und bei fremden Discs bleiben stille Schäden unbemerkt. nodtools eigene Prüfung (`--validate`) taugt nicht:
  Sie lehnt gesunde, verkleinerte WBFS-Dateien wegen unbenutzter Blöcke ab
- `tools/find_spin_loops.py` findet 53 Warteschleifen, die der Compiler entfernen könnte. Einzeln ansehen in M2
- 265 Zugriffe auf Systemregister ohne Wirkung, siehe `STUBS.md`
- Die Tests laufen nur unter Linux, Windows ist ungeprüft
