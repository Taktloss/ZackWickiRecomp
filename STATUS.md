# STATUS

**Meilenstein M1:** angenommen (Prüfer, 27.12.2026).
**Meilenstein M2:** angenommen (Prüfer, 27.12.2026, nach einer Ablehnung). **M3** läuft, vom Nutzer freigegeben.

## M2, geprüft (selbst ausgeführt, 27.12.2026)
- **Start:** Sicherheitshinweis, Capcom-Logo, 3D-Titel; danach auch Fernseh-Einstellungen und die Frage nach dem Speicherstand.
  Eingabe bisher nur A-Taste über die nachgebildete Fernbedienung (`WIICOMPILED_INPUT_SCRIPT`)
- **Dauer:** 330 s am Titel ohne Absturz, Bild bewegt sich bis zum Schluss (Kamerafahrt durch vier Welten)
- **Flackern:** jedes gezeigte Bild aufgenommen (`tools/flicker.sh 22`, leerer Shader-Speicher, auch der des Grafiktreibers), ausgewertet in
  576 Kacheln: zwei Läufe mit 880 und 871 Bildern über Hinweis, Logo und Titel, 0 Treffer. Gegenproben in `tools/tests/test_flicker_eval.py`
- **SDK-Zuordnung** (`tools/match_sdk.py`): 345 Ersatzfunktionen der Laufzeit zugeordnet, 100 ohne Gegenstück im Spiel, 0 Widersprüche, 0 doppelte Ziele
- **Drei Bildpuffer:** Das Spiel kopiert mitten im Bild nur zum Löschen (`8027AD2C`) und einmal am Ende das fertige Bild (`8027AC5C`).
  Gezeigt wird nur die zweite Kopie

## M2, behoben
| Fehler | Wirkung |
|---|---|
| Fernsehnorm `0x800000CC` war 0 (NTSC) | Absturz beim Lesen des Videochips (`OSGetFontEncode`); jetzt PAL |
| Bildende wartet in `802819EC` auf einen 60-Hz-Wecker, den nichts zustellte | Spiel stand nach dem ersten Bild |
| `GXReadDrawSync` (`802B4DB4`) las über einen Nullzeiger | Spiel hielt die Grafik für beschäftigt und zeichnete nicht |
| Kein Boot-ROM: `__OSReadROM` meldete Fehler | Schrift-Leser wiederholte endlos; jetzt leeres ROM, das Spiel schaltet die Systemschrift ab |
| Voreinstellung übersprang Zeichenaufrufe, deren Shader noch fehlten; dazu ein Shader-Vorrat von Mario Kart Wii | beim ersten Start ein falsches Einzelbild vor dem Titel, Sicherheitshinweis vom Ladebild verdeckt (Befund des Prüfers). Jetzt wartet das Spiel auf Shader, der Vorrat ist raus |
| `stack.sh` suchte das Spiel nach dem Namen | beendete einen Testlauf von MadWorldRecomp; jetzt nur der eigene Prozess |

## Offen aus M2
- Beim allerersten Start steht das Spiel vor dem Titel einmal 0,4 bis 0,7 s im Schwarzbild, weil Shader kompilieren (Shader-Vorrat in M3)
- Bei 854 × 480 ist die rechte Pixelspalte schwarz
- Kein Vergleich der Bilder mit Dolphin, kein Ton angehört (Läufe stumm)
- Systemschrift fehlt. Ob das Spiel sie irgendwo sichtbar braucht, ist offen. Dolphins freie Ersatzschrift wäre möglich, Lizenz vorher prüfen
- Sprache ist Englisch, weil die Laufzeit keine Systemsprache liefert (`SCGetLanguage`, `802D6F50`). Deutsch wäre eine Einstellung
- Die nachgebildete Fernbedienung hat einen Nunchuk, das Spiel braucht keinen. Zeigen, Drehen, Schütteln und echte Wiimote ungetestet
- Zum Testen: kein fertiger Debug-Modus gefunden, aber 41 Stufen samt `STAGE_TEST` (`STG_00_00`) auf der Disc. Funktionen mit Stufennummer:
  `80178C24` bis `80178EA4`, `801F1114`. Daraus einen Stufensprung bauen
- `tools/find_mmio.py` nennt 42 Funktionen mit Hardwarezugriff ohne Ersatz (Fehlerbildschirm, Debugger, Herunterfahren, GameCube-Pad …).
  Läuft eine davon, bricht das Spiel mit Meldung ab
- Eine Meldung `[audio] output queue full` je Lauf, nicht untersucht

# M1

## Geprüft (selbst ausgeführt, 27.12.2026)
- **Disc:** alle 4.371 Dateien und `main.dol` bytegleich mit dem, was Dolphins `dolphin-tool` aus derselben NKit-Datei entpackt.
  Einzige Unterschiede: Dolphin legt den leeren Ordner `Debug` und `disc/` an
- **Formattest** (`tools/formattest.py`): 10 Lesewege (WBFS, WBFS geteilt, ISO, CISO, GCZ, RVZ, WIA, NKit 1 als GCZ und ISO, Ordner) liefern
  gleiche Hashes, die meisten unter falscher Endung gelesen. 8 Fehlerfälle (fehlendes `.wbf1`, abgeschnittene Dateien, andere Fassung …) werden
  mit Meldung abgelehnt. Standardformate mit der MadWorld-Disc geprüft, NKit 1 mit Zack & Wiki
- **Funktionsliste:** 13.794 Funktionen: 13.780 aus decomp-toolkit, 14 zweite Einsprünge in den 13 von darkuni genannten Doppel-Funktionen
  (eine hat drei Einsprünge). 33 Werte, die wie Codezeiger aussehen, einzeln geprüft (`keine_funktionen.txt`)
- **Übersetzung:** 13.837 Funktionen, keine fehlt, 0 unbekannte Befehle. Die 43 zusätzlichen legt der Übersetzer selbst an
- **Sprungtabellen:** 315 Tabellen mit 5.470 Zielen, alle vollständig übersetzt (`tools/check_jump_tables.py`, liest unabhängig vom Übersetzer).
  Anzahl vom Prüfer mit eigenem Weg bestätigt; bis dahin übersah das Werkzeug `80282A78`, weil sie über r12 springt
- **Kompiliert:** alle 13.837 Funktionen (Clang, 277 Bündel, 0 Fehlschläge), keine fehlenden oder doppelten Symbole
- **Übersetzer-Tests:** 1.443 von 1.443. **Gegentests der Werkzeuge:** 65 von 65; baut man eine der Prüfungen aus, werden sie rot (7 Gegenproben)
- **CPU-Vergleich:** 199.322 Ergebnisse gegen Dolphins Interpreter: 186.970 bitgleich, 12.352 durch benannte Regeln zugelassen, 0 Fehler.
  Gegen qemu (75.008): 73.133 bitgleich, 1.875 zugelassen, 0 Fehler
- Von den 185 Befehlsarten des Spiels fehlen in den CPU-Tests nur 16 Befehle (Zählung des Prüfers: Cache samt `dcbz_l`, `rfi`, `sc`, `mtfsb1`, Segmentregister, Traps …), alle im SDK
- Echte Doubles in Paired-Befehlen: keine Leser im Spiel (`tools/check_wide_paired.py`)
- **Symbolabgleich** (`projects/rtzp08/sdk_map.txt`): 2.067 Namen, 320 davon durch decomp-toolkit bestätigt, 0 Widersprüche.
  Die elf Adressen aus `PLAN.md` Abschnitt 6 stimmen

## Behoben
| Fehler | Wirkung |
|---|---|
| Sprungtabelle `80040AD8` (in `800406A0`) nicht aufgelöst: Tabellenadresse steht 195 Befehle davor, gesucht wurde 192 zurück | neun Fälle fehlten ohne Meldung; das Spiel wäre dort abgebrochen |
| Unbekannte Spielkennung galt dem Übersetzer als Mario Kart Wii | Ersatzfunktionen wären an falsche Adressen gebunden worden; jetzt eigene Region `Rtzp08` |

## Vermutet
- 1.747 Namen in `sdk_map.txt` sind nur nach Reihenfolge und Größe zugeordnet. Vor jeder Ersatzfunktion den Code ansehen.
  Gestützt vom Prüfer: 6.277 von 6.277 Aufrufen zwischen benannten Funktionen treffen in der EU-Fassung die zugeordnete Adresse

## Offen
- Der äußere Disc-Kopf nennt Revision 1, Spielpartition und TMD nennen 0. Ob es eine zweite EU-Fassung gibt, ist nicht geprüft
- `projects/rtzp08/dateien.sha1` beruht auf einer einzigen NKit-Datei. Abweichungen sind deshalb nur eine Warnung
- NFS ist ungetestet (keine echte Datei)
- Mit `--jede-fassung` und bei fremden Discs bleiben stille Schäden unbemerkt. nodtools eigene Prüfung (`--validate`) taugt nicht:
  Sie lehnt gesunde, verkleinerte WBFS-Dateien wegen unbenutzter Blöcke ab
- `tools/find_spin_loops.py` findet 53 Warteschleifen. In M2 durchgesehen: ersetzt oder nur in Debugger, Fehlerbildschirm und Hardware-Code, den die Laufzeit ersetzt.
  Schleifen, die eine Abfragefunktion aufrufen (wie das Bildende), findet das Werkzeug nicht
- 265 Zugriffe auf Systemregister ohne Wirkung, siehe `STUBS.md`
- Einige der 43 Zusatzfunktionen liegen mitten im Code (`802C0000`, `802D0000`, `80390000`). Vermutlich harmlos, nichts ruft sie auf
- Die Tests laufen nur unter Linux, Windows ist ungeprüft
