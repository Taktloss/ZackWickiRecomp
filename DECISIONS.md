# Entscheidungen

| Datum | Entscheidung | Grund | Stand |
|---|---|---|---|
| 26.12.2026 | Basis ist Variante A: Engine aus MadWorldRecomp (`78174c2`) | Rechengenauigkeit, Aurora, Korrekturen gelten für beide Spiele | mit dem Plan freigegeben |
| 26.12.2026 | Projekt unter GPL-3.0 | folgt aus der Basis | mit dem Plan freigegeben |
| 27.12.2026 | Eigene Region `Rtzp08` statt der Voreinstellung | sonst bindet der Übersetzer Ersatzfunktionen von Mario Kart Wii an falsche Adressen | gilt |
| 27.12.2026 | NKit 1 liest `tools/nkit.py`, alles andere `nodtool` als eigenes Programm | nod kennt kein NKit 1; für das fertige Programm bleibt die C-Schnittstelle von nod offen (M6) | gilt |
| 27.12.2026 | Die Fassung entscheidet der Hash der `main.dol` | der äußere Disc-Kopf nennt Revision 1, Spielpartition und TMD nennen 0 | gilt |
| 27.12.2026 | Werkzeuge zum Bauen, Starten und Zuordnen (`match_sdk.py`, `build_game.sh`, `run_game.sh` …) erst in M2 übernehmen | sie enthalten MadWorld-Adressen und lassen sich vorher nicht prüfen | gilt |
| 27.12.2026 | CPU-Abweichungen und NaN-Verhalten wie in MadWorldRecomp | gleiche Engine; Regeln stehen in `tools/cputest/run.py` | übernommen |
| 27.12.2026 | Ersatzfunktionen, die es nur in Zack & Wiki gibt, melden sich unter `0xE0…` an (MadWorld: `0xF0…`) | eine Datei der Laufzeit bleibt für alle Spiele gleich | gilt |
| 27.12.2026 | Gezeigt wird jede fertige Bildkopie aus `8027AC5C`; die Löschkopie `8027AD2C` geht nur in den Bildspeicher | sonst Flackern mit halbfertigen Bildern (Befund von darkuni) | gilt |
| 27.12.2026 | Bildmodus 480 Zeilen bei 60 Hz | die Laufzeit meldet 60 Hz erlaubt; Progressive Scan (`802D6FBC`, vermutet) ist aus | gilt |
| 27.12.2026 | Skripte beenden nur Prozesse, die sie selbst gestartet haben | ein MadWorld-Lauf wurde versehentlich beendet | gilt |
| 27.12.2026 | Maus ist die Hauptsteuerung: Zeigen = Mauszeiger, A = Linksklick, B = Rechtsklick, Neigen und Drehen = Mausrad (Wunsch des Nutzers; Kurbeln zusätzlich mit gehaltener Taste und kreisender Maus), Ziehen/Sägen/Pumpen = Taste halten und Maus bewegen, Schütteln = eigene Taste oder schnelle Mausbewegung. Echte Wiimote bleibt möglich | vom Nutzer bestätigt; das Spiel ist fast nur Zeigen und Klicken. Zeiger und Klicks in M3, Gesten in M4, Gefühl prüft der Nutzer selbst | gilt |
| 27.12.2026 | Links halten und ziehen löst einen Schwung in Zugrichtung aus, je 0,4 halbe Bildhöhen einen | der Hebel im Flugzeug gehört zum Weg ins erste Level, Kippen allein bewegt ihn nicht; Feinabstimmung in M4 | gilt |
| 27.12.2026 | Shader-Vorrat gepackt im Repo, nur Grafikzustände | 12 MB werden 96 kB, keine Texturen und kein Spielcode | gilt |
| 27.12.2026 | GitHub: privates Repo, Commits nur mit der anonymen GitHub-Adresse | Wunsch des Nutzers | gilt |
| 27.12.2026 | Setup-Menü schon in M4 statt M6, übernommen aus MadWorldRecomp, zusätzlich vor dem Spielstart | Wunsch des Nutzers; die Einrichtung auf fremden Rechnern bleibt M6 | gilt |
| 27.12.2026 | Eine Taste gehört immer nur zu einer Aktion | sonst löst ein Klick unbemerkt zweierlei aus | gilt |
| 27.12.2026 | Spielsprache: Auswahl im Menü, sonst die des Rechners, sonst Englisch | ersetzt die Spracheinstellung der Wii (`SCGetLanguage`) | gilt |
| 27.12.2026 | Ziehen nach oben/unten (Maus) und Schnippen des rechten Sticks schieben die Fernbedienung zugleich vor/zurück; linker Gamepad-Stick ist der Zeiger; Nunchuk-Aktionen ohne Voreinstellung | die Säge liest nur vor/zurück, der Hebel nur hoch/runter, eine Hand tut beides; ohne Stick-Zeiger war das Spiel mit Gamepad nicht spielbar; das Spiel braucht kein Nunchuk | gilt |
| 27.12.2026 | HD-Texturen (M8): Laden der Ersatztexturen aus MadWorldRecomp übernehmen, sobald es dort läuft | Nutzer lässt es dort gerade einbauen, gleiche Laufzeit als Grundlage | gilt |
| 27.12.2026 | Zweite Steuerungsvorlage im Setup-Menü (M6), wählbar neben der jetzigen, danach frei belegbar: Maus = Zeiger, links A, rechts B; Bewegungen mit gehaltener mittlerer Taste oder Strg + Maus, mit Q/E, R/F, Umschalt oder mit rechtem Stick und LT. Echte Wiimote über Bluetooth oder DolphinBar (Modus 4) mit Tasten, Bewegung und, mit Sensorleiste, Zeiger | Wunsch des Nutzers; echte Wiimote noch nicht getestet | geplant |
| 27.12.2026 | Erklärbilder im Spiel zeigen die gewählte Steuerung, im Stil des Spiels nachgebaut (M6) | Wunsch des Nutzers; eigene Bilder, keine Texturen der Disc im Repo | geplant |
| 27.12.2026 | Steam Deck ist Ziel: ganz mit Sticks, Tasten und Trackpads bedienbar, 1280×800, lesbare Menüs (Bedienung M6, Bildrate M7, Paket M9) | Wunsch des Nutzers; auf einem echten Deck noch nichts getestet | geplant |
| 27.12.2026 | M5 verkürzt: Die Level ab 3/1 werden nicht mehr durchgespielt, sondern angesprungen, angespielt und mit einem Testbefehl beendet. In den Unterlagen steht dafür „angespielt“ | Wunsch des Nutzers: 15 bis 20 Stunden Durchspielen sind zu viel. Offen bleibt damit, ob jedes Rätsel dieser Level lösbar ist | gilt |
| 27.12.2026 | Haltungen auf X (quer) und Q (aufrecht), am Gamepad LT und LB. Neigen von Hand auf Strg + Maus, am Gamepad L3 + linker Stick. Rad dreht endlos | Kurbeln, Geschütze und Werfen brauchen Haltung und Bewegung zugleich; mit dem Rad allein ging nur eine Achse | gilt, im Spiel bestätigt (5/0, 7/0) |
| 27.12.2026 | „Finish this level now“ wartet Zwischenszenen ab, nimmt in 8/1 den Merker 0x32 statt der Truhe und ist in 7/2, 7/3 und Gebiet 9 gesperrt | Sonst sucht die Schlussszene ein Schatzmodell, das es dort nicht gibt, schreibt über einen Nullzeiger und beschädigt den Speicher (Absturz beim nächsten Laden) | gilt |
| 27.12.2026 | Für M5 zählen bei Gestenarten, die nicht im Spiel ausgeführt wurden, die gemessenen Werte | Entscheidung des Nutzers („Messung reicht“): alle Stellen freizuspielen dauert Stunden | gilt |
| 27.12.2026 | Windows-Fassung wird unter Linux mit llvm-mingw 20260616 gebaut (`tools/build_windows.sh`), ohne libusb | Engine verlangt llvm-mingw. libusb dient nur dem GameCube-Adapter | gilt |
| 27.12.2026 | Töne der Fernbedienung: „Automatic“ nimmt die echte Fernbedienung, wenn eine verbunden ist, sonst die PC-Lautsprecher; „Always PC speakers“ für ruckelndes Bluetooth. Auf dem PC 12 dB angehoben, eigener Regler | Wunsch des Nutzers. Ohne Anhebung lagen sie 27 dB unter dem Spielton, auf der Wii hält man den Lautsprecher in der Hand | gilt, mit echter Fernbedienung ungeprüft |
| 27.12.2026 | Testläufe der Windows-Fassung sind doppelt stumm: `SDL_AUDIO_DRIVER` erst innerhalb von Wine gesetzt, Wines Tontreiber abgeschaltet | die von außen gesetzte Variable kam nicht an, der Nutzer hörte den Testlauf | gilt |
