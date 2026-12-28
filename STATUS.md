# STATUS

**Meilenstein M1:** angenommen (Prüfer, 27.12.2026).
**Meilenstein M2:** angenommen (Prüfer, 27.12.2026, nach einer Ablehnung).
**Meilenstein M3:** angenommen (Prüfer, 27.12.2026).
**Meilenstein M4:** angenommen (Prüfer, 27.12.2026).
**Meilenstein M5:** angenommen (Prüfer, 27.12.2026, nach einer Ablehnung), auf Wunsch des Nutzers verkürzt (`DECISIONS.md`).
**Meilenstein M6:** angenommen (Prüfer, 27.12.2026, Commit `ac3311f`, nach einer Ablehnung).
**Meilenstein M7:** angenommen (Prüfer, 27.12.2026, Commit `b4dcd94`). Nachbesserung für krumme Bildraten `2c9cc94` danach nicht erneut geprüft.
**Meilenstein M8:** angenommen (Prüfer, 27.12.2026, Commit `d04ccbe`). Mängel danach behoben, siehe unten.
**Meilenstein M9:** angenommen, soweit hier prüfbar (Prüfer, 28.12.2026, Commit `4fc31fb`, nach einer Ablehnung). Der Test auf dem Steam Deck aus dem Plan steht aus. Steam Deck und echtes Windows sind offen.

## Nach M9: Menü in fünf Sprachen (selbst geprüft, 28.12.2026), nicht vom Prüfer angesehen
- **F10-Menü, Tastennamen und Hinweise im Spiel** jetzt auch auf Französisch, Italienisch und Spanisch (`engine/wiicompiled/runtime/src/menu_texts.inc`).
  Im echten Programm alle Seiten je Sprache angesehen, nichts abgeschnitten. `tools/tests/test_menuetexte.py` hält Quelltext und Tabelle gleich.
  Nicht im Bild geprüft: Rückfragen und die Eingabe einer neuen Taste. Übersetzungen nicht von Muttersprachlern gelesen
- **Pakete damit neu gebaut** (AppImage `795e4173…`, ZIP `1676403b…`), kein Spielcode. Erster Start gebaut und Spiel gestartet: Linux auf Italienisch bis ins
  Menü, Windows unter Wine. Bei stark ausgelastetem Rechner blieb es unter Wine über 45 s schwarz: Das Einlesen der 4376 Disc-Dateien dauert dort lange
  (auf freien Kernen gemessen etwa 15 s), kein Hänger. Auf echtem Windows nicht gemessen
- **Pakete ohne Wii-Schlüssel** (v0.9.1, AppImage `db116973…`, ZIP `fdd8defe…`): RVZ, WIA, NKit und entpackte Ordner gehen ohne Schlüssel, ISO, WBFS, CISO und GCZ
  mit einer Schlüsseldatei des Spielers. 37 von 37 Fällen in `test_disc.py`, voller Erststart Linux (entpackter Ordner) und Windows unter Wine (NKit).
  NFS und eine echte `keys.bin` einer Wii nicht getestet
- **Testdaten für Mario Kart Wii** aus der Vorlage samt dem einen Test dazu entfernt, auch aus dem Verlauf. Alle Commit-Nummern haben sich dadurch geändert
- **Ordnerauswahl beim ersten Start** (v0.9.2, AppImage `ee06040a…`, ZIP `026ccb1c…`), in fünf Sprachen, mit Tastatur, Maus und Gamepad bedient. Linux ganz durchgespielt:
  anderer Ordner mit Umlaut, Abbruch und Weitermachen, zweiter Start, verschobener Ordner, fehlender Ordner, kein Schreibrecht. Windows unter Wine: gemerkter
  Ordner `C:\Spiele ü`, gebaut und zweiter Start. Nicht getestet: echte SD-Karte, zu wenig Platz, Laufwerk mit `noexec`
- Kleine Punkte des Prüfers zu M9: „Spielcode umwandeln“ statt „Spiel übersetzen“, Platzangabe in zwei Anleitungen, Testdaten der Vorlage nicht im Quelltext-Archiv

## M9, geprüft (selbst ausgeführt, 28.12.2026)
Alles auf dem Entwicklungsrechner mit 4 Kernen, ohne echtes Fenster (gamescope), stumm
- **Pakete:** `ZackWiki-x86_64.AppImage` (107 MB) und `ZackWiki-Windows.zip` (117 MB), gebaut mit `tools/paket/linux.sh` und `windows.sh`.
  Beim ersten Start wird die eigene Disc gelesen, übersetzt, kompiliert und gebunden, danach startet das Spiel
- **Kein Spielcode:** `tools/paket/pruefen.py` vergleicht jede Datei mit 150.028 Stücken aus `main.dol` in jeder Lage und 3962 Prüfsummen und sucht Namen
  übersetzter Funktionen: Linux 1063 Dateien, Windows 1401 Dateien, beide ohne Fund. Gegenprobe am fertig gebauten Spiel: 13.512 Namen und 214.339 Stücke gefunden.
  Dazu 9 feste Tests mit eingeschmuggelten Daten. Allgemeine Inhalte (zlib-Meldungen, Zeichentabellen u. a.) sind einzeln mit Herkunft ausgenommen
- **Linux:** in einem nackten Ubuntu 22.04 ohne Netz und mit schreibgeschütztem Paket in 73 s gebaut (früherer Paketstand), Spiel lief bis zu den TV-Einstellungen.
  Mit dem jetzigen Stand: nach Abbruch neu gebaut in 70 s, bis zum Titel
- **Windows, nur unter Wine:** aus dem entpackten ZIP in Ordnern mit Umlaut und Leerzeichen gebaut in 95 bis 112 s, bis zum Titel mit 60 Bildern je Sekunde.
  Der Übersetzer liefert dort bei allen 13.512 Funktionen denselben Inhalt wie unter Linux
- **Startfenster:** mit Tastatur und (nachgebildetem) Gamepad bedient, falsche Datei wird mit Erklärung abgelehnt. Abbruch beim Lesen und beim Bauen: keine
  Prozesse übrig, nächster Start baut weiter. Verschobener Datenordner startet ohne Neubau, Inhalt von `nand` bleibt
- **Disc-Leser des Pakets:** 25 von 25 Fällen (alle Formate, falsche Endungen, abgeschnitten, verändert, falsche Fassung). „Trotzdem nehmen“ bei einem geänderten
  Byte im Fenster geprüft
- **Tests:** 112 Werkzeugtests, 1447 Übersetzertests, Menütest
- **Dabei gefunden und behoben:** Unter Windows stürzte das Spiel bei Umlauten im Pfad ab (auch im Benutzernamen), weil `WIICOMPILED_MODS` in der alten
  Zeichentabelle gelesen wurde
- **Icon** der Laufzeit war noch das von Mario Kart, jetzt ein eigenes

- **Nach der Ablehnung behoben:** Benutzername und Ordner dieses Rechners standen in den Programmen (jetzt neutral, `pruefen.py` sucht danach, mit Gegentest);
  Lizenztexte ergänzt (Tomlyn, zak-wiki-recomp, mingw-w64, Stammzertifikate, GPL/LGPL), Quelltext-Archiv `ZackWiki-Quellen.tar.xz`; Platzprüfung auch beim
  Neubau; verständliche Meldung bei fehlenden Rechten; Fehlergrund steht in `einrichtung.log`; `work/disc.neu` bleibt nicht liegen
- **Fünf Sprachen:** Startfenster, Meldungen und Anleitung. Dateiwahl, Ablehnung und Bauen in allen fünf Sprachen im Fenster angesehen, Texte passen.
  Übersetzungen nicht von Muttersprachlern gelesen

### Offen in M9
- Die Pakete enthalten seit 28.12.2026 keine Wii-Schlüssel mehr (`tools/paket/schluessel.py`)
- **Steam Deck und echtes Windows ungetestet**, Direct3D 12 ebenso (Vulkan ist erste Wahl). Unter Windows muss die Visual-C++-Laufzeit vorhanden sein; die Meldung
  dazu wurde noch nicht ausgelöst
- Die Pakete sind nicht signiert, Windows warnt beim ersten Start

## Nach M8 behoben, selbst geprüft (28.12.2026), nicht noch einmal vom Prüfer angesehen
- **Hinweisbild mit der Handschlaufe** wird übersprungen (Wunsch des Nutzers), abschaltbar unter SPIEL, `[game] skip_strap_screen`. An: Titel nach
  etwa 12 s ohne Tastendruck. Aus: Bild wie im Original. Logo und TV-Einstellungen bleiben
- **Vollbilder verschoben (Fehler aus M7):** Mit Zwischenbildern hingen Hinweisbild und Capcom-Logo um einen halben Bildschirm daneben, solange
  der Spielzeiger in der Mitte stand. Die Erkennung des Zeigers hielt sie für den Zeiger. Dieselbe Ursache hatte der Streifen am Rand nach F10 (M8, B-2)
- **Frischer Bau startete nicht (Fehler aus M7):** Der Übersetzer las `1'000'000'000` als Textanfang und übersah sechs Ersatzfunktionen in `vi.cpp`.
  Ein alter Bauordner verdeckte das. Behoben mit Test
- **Stufensprung** hing nach 3/1 und 8/1, wenn 1/0 noch lud: Eine Tonbank landete an Adresse 0 über den Systemdaten. Der Sprung wartet jetzt das Ende
  des Ladens ab. Beide Fälle vorher zuverlässig nachgestellt, danach gelaufen. Im normalen Spiel kommt dieser Wechsel nicht vor
- **HD-Schrift bei 1x** war blass: 2D-Bilder haben jetzt Stufen nur bis zur Originalgröße. Den vollen Gewinn zeigt das Paket ab etwa 2x
- Schnelles Umschalten des Pakets 16 bis 45 ms (vorher bis 182), Leerzeichen im Zielordner, Aufräumen nach Abbruch, Reihenfolge der Mods ohne Groß/Klein

## M8, geprüft (selbst ausgeführt, 27.12.2026)
Testläufe ohne Fenster (gamescope, Radeon RX 9070 XT, 4 Kerne). Nicht auf echtem Bildschirm, Windows oder Steam Deck
- **Mods:** Ordner in `work/mods`, eigene Seite MODS im F10-Menü. Texturpakete schalten im laufenden Spiel, Datei-Mods beim nächsten Start;
  im Menü vor dem Spielstart gilt die Wahl noch für diesen Start (Protokoll: 1 bzw. 0 Datei-Ordner). Datei-Mod mit blau gefärbter Stufe 2/0 im Bild gesehen
- **Texturen der Disc** (`tools/disc_textures.py`): 5565 Stück. Vergleich mit einem Mitschnitt in 2/0: 199 von 202 gefunden, alle Bilder gleich.
  Zwei der drei übrigen seitdem ergänzt (Handschlaufen-Hinweis und TV-Einstellungen), offen ist das Capcom-Logo 848×480
- **HD-Paket** (`tools/hd_texturen.py`): 5487 Texturen, 4,1 GB, etwa 10 min. In einem Lauf durch Titel, Karte, 2/0, 1/0, 3/2 und 4/1 blieben nur das Logo und
  15 meist 8×8 kleine Texturen ohne HD-Fassung. Bilder daraus (Schrift, Menü, Hinweise, drei Stufen) nebeneinander angesehen, Inhalt gleich
- **Treue:** 5241 Texturen (ohne die BMP-Bilder) verkleinert gegen das Original: Farbe im Mittel 2,3 von 255 daneben, 99 % unter 12, größter Wert 18.
  **Dabei gefunden und behoben:** gleichmäßig halb durchsichtige Texturen wie Wasser waren undurchsichtig geworden
- **Ruckler** (1920×1080, 60, dieselben drei Stufensprünge im selben Lauf): größter Abstand zweier Ausgaben mit Paket 34 ms, ohne 49 ms. Der Lauf mit Paket kam
  zuerst. Umschalten im Spiel 29 und 44 ms. Bei 3440×1440 und 175 Hz mit Paket 169 Ausgaben je Sekunde, Spiel 30,00
- **Grafikspeicher** des ganzen Rechners: 4,7 GB mit, 3,2 GB kurz nach dem Wiedereinschalten. Zwischenspeicher der Ersatztexturen auf 1 GB begrenzt
- **Windows** unter Wine: 5487 Texturen in 195 ms angemeldet, HD-Handschlaufenbild gesehen; keine Stufe gespielt
- Tests: 99 Werkzeugtests, Menütest, Konfigurationstest, Aurora 22 von 22, Patches 0001 bis 0004 auf frischem Stand gleich dem Baum

### Offen in M8
- 230 Konzeptzeichnungen der Bildergalerie (`/Layout/bmp`): HD-Fassung ist im Paket, der Name nach der am TV-Bild belegten Umrechnung gerechnet, in der Galerie
  selbst **nicht gesehen** (muss erst freigespielt werden). Passt er nicht, erscheint das Original
- Filme bleiben wie sie sind. Auf Karten mit wenig Speicher und auf dem Deck ungetestet

## M7, geprüft (selbst ausgeführt, 27.12.2026)
Alles im Testlauf ohne Fenster (gamescope, Radeon RX 9070 XT, 4 Kerne). **Nicht auf einem echten Bildschirm, nicht auf einem Steam Deck**
- **Takt des Spiels:** Titel 60 Bilder je Sekunde, Speichermenü und Stufen 30. Die übernommenen Zwischenbilder waren für ein 60er Spiel gebaut
  und verwarfen hier jedes Zwischenbild. Jetzt gemessen in 2/0: „60“ → 59,9 Ausgaben je Sekunde, „120“ → 119,8 (Abstand im Mittel 8,34 ms,
  Streuung 1,14 ms), „360“ → 350 bis 356
- **Tempo gleich:** drei Läufe nebeneinander mit 30, 60 und 120, je 20 s: Spieluhr 59,90/59,95/59,90, Bildtakte 60,00, Spielbilder 30,00 je Sekunde
- **Rätsel gleich:** gleiche Eingaben an der Palme in 2/0, Zustandswechsel auf 1 Spieltakt gleich; Baum in 1/2 mit der Maus gefällt nach
  211/210/211 Takten. Losschütteln am Anfang von 1/2 in allen drei Läufen. Der Prüfer verglich dazu die
  Säulenstücke in 2/4 und den Hebel in 5/0: höchstens 1 Takt Unterschied
- **Überlast** (zwei Läufe, 4-fach, 360 gefordert, Grafikkarte 95 %): Es fallen Zwischenbilder weg (rund 304 je Sekunde), das Spiel bleibt bei 30,00
- **Zeiger** wird in jedem Bild neu gezeichnet, dort wo die Maus gerade ist (142 neue Stellen in 217 Bildern, das Spiel selbst liefert 43).
  Lichtfleck am Boden, HUD und 2D-Menüs bewegen sich weiter mit 30
- **Zeiger gegen Maus** (`tools/zeigerpruefung.py`, je 5 Stellen): 16:9, 21:9 mit Balken, 21:9 gestreckt und 4:3 auf 1 bis 2 Pixel.
  **Dabei gefunden und behoben:** In 4:3 lief der Zeiger senkrecht 1,28-mal zu weit, gemessen bis 57 Pixel daneben (Fehler von vor M7). Auch die Erklärbilder
  rechneten in 4:3 mit 16:9, jetzt an der Palme in 2/0 richtig gesehen
- **Auflösung:** 1x, 2x und 4x mit 120, 8x mit SMAA mit 60 Bildern je Sekunde bei 2560×1440, Bilder angesehen, sauber. FSR 1 bei 21:9 gesehen.
  3x und 6x nicht einzeln angesehen; MSAA gibt es nicht im Menü, nur SMAA
- **Flackern:** 8 s bei 120 mit Laufen gefilmt, 902 Bilder. 22 auffällige, die angesehenen zeigen den Lichtfleck, der nach einem Maussprung nachgleitet
- **Umschalten** im laufenden Spiel über F10 → BILD: 60, Original, Wie der Bildschirm, 360, 300, wirkt sofort
- Aurora-Tests 22 von 22 (`tools/test_zwischenbilder.sh`), Menütest, Konfigurationstest, 95 Werkzeugtests. Windows gebaut und unter Wine bis zum
  Titelbild gestartet, Bildrate dort nicht gemessen
- **Bekannte Grenze:** Unter X11 meldet SDL keine Bildschirmrate, wenn der Pixeltakt über 2147 MHz liegt (Überlauf in `SDL_x11modes.c`, gesehen bei
  2560×1440 mit 480 Hz, etwa ab 4K mit 240 Hz). „Wie der Bildschirm“ nimmt dann 60; eine feste Zahl wählen hilft
- **Nach der Abnahme behoben**, selbst gemessen, nicht noch einmal vom Prüfer angesehen: Raten, die nicht durch 30 teilbar sind, wurden abgerundet
  (144 Hz → 119 Bilder). Jetzt wechselt die Zahl der Zwischenbilder von Spielbild zu Spielbild: 175 Hz → 171, 144 Hz → 141 Bilder je Sekunde,
  Spielbilder weiter 30,00. `tools/hinweise.py --help` zeigt die Hilfe, statt einen Ordner anzulegen
- Der Nutzer hat die Fassung `b4dcd94` am eigenen Bildschirm (3440×1440, 175 Hz) gut 4 min ohne Absturz gespielt, eine Rückmeldung zum Bild fehlt noch
- **Offen:** VRR, Steam Deck, echtes Windows, Gefühl der Maus, Rätsel mit engem Zeitfenster (Angel in 2/2, Endgegner) bei verschiedenen Bildraten

## M6, geprüft (selbst ausgeführt, 27.12.2026)
- **Menü** neu: Piratenlook (Holz, Pergament, Zeichnung und Logo zur Laufzeit von der eigenen Disc) und schlichtes modernes Design, wählbar unter
  SPIEL; Deutsch, wenn das Spiel deutsch ist, sonst Englisch. Ein Zeiger für Maus, Tasten und Gamepad, Inhalt bei 21:9 in der Mitte
  (`tools/test_setup_menu.sh`, beide Designs, Tastatur und Gamepad, Klicks bei 854×480 und 3440×1440; im Programm bei 1720×720 gesehen)
- **Zwei Steuerungsvorlagen** „Ziehen mit A“ und „Bewegungstaste“, danach frei belegbar. Eigene Belegung bleibt beim Wechsel gespeichert und kommt
  zurück (im Programm nur mit dem Gamepad ausprobiert). Neigen, Schwingen und Schütteln beider Vorlagen im Spiel gemessen
- **Erklärbilder** zeigen Maus, Tasten oder Gamepad statt der Wii-Fernbedienung, mit den belegten Tasten, dazu LOS! und HALT!
  (`runtime/src/control_hint.cpp`, Zustand aus dem Spielspeicher, `GESTEN.md`). Im Spiel gesehen: beide Bilder an der Palme in 2/0, Wechsel zum
  Gamepad, Vorlage 2 mit den Haltungen 12 bis 25 (Nummer dafür von Hand gesetzt), Pause blendet aus, abschaltbar, bei 21:9 gestreckt
  und mit schwarzen Balken, deutsch und englisch. Mit echter Fernbedienung kommen die Originale (nicht getestet, kein Gerät)
- **Ohne Maus und Tastatur** bei 1280×800 mit dem Test-Gamepad: Startmenü, Einstellungen, umbelegen, Spiel starten bis zur Wahl des Spielstands,
  Menü im Spiel (L3+R3), beenden mit Rückfrage. Dabei behoben: B im Startmenü löschte die Markierung, A tat danach nichts mehr.
  **Nicht auf einem echten Steam Deck getestet**
- **Einrichtung** `./einrichten.sh`: auf einem nachgestellten fremden Rechner geprüft (bubblewrap: frischer Klon an anderem Ort mit Leerzeichen im Pfad,
  leerer Benutzerordner, kein Netz): Werkzeuge, Disc (NKit), Übersetzen, Bauen (4 Kerne, 334 s), Startmenü-Eintrag, das gebaute Spiel startet.
  **Nicht geprüft:** die Downloads selbst (Quellen lagen als Kopie bereit; die drei Commits gibt es bei GitHub), eine andere Distribution (Paketnamen
  für Debian und Arch sind aus dem Gedächtnis, für Fedora nachgesehen), Steam Deck
- **Windows-Fassung** neu gebaut und unter Wine gestartet: neues Menü gesehen. Einrichtung unter Windows gibt es noch nicht
- Fehlt die entpackte Disc, sagt das Programm das in einem Fenster (deutsch oder englisch) statt nur im Protokoll. Wird der ganze Ordner
  verschoben, findet `tools/run_game.sh` die Disc am neuen Ort

- **Nach der Ablehnung behoben** und im Spiel oder im nachgestellten Rechner nachgestellt: Was beim Schließen des Menüs noch gedrückt ist, zählt erst
  nach dem Loslassen für das Spiel (A auf WEITERSPIELEN griff vorher die Palme). Eine beschädigte Disc wird gemeldet und nicht übernommen
  (`--trotzdem` erzwingt sie), eine neu genannte Disc wird wirklich gelesen, auch mit relativem Pfad. Erklärbilder wechseln mit jedem Knopf und
  Stick zum Gamepad und mit der Maus zurück. Q belegen blättert nicht mehr um, Escape führt zurück auf EINSTELLUNGEN
- Es gibt nur einen Platz für die eigene Belegung: Wer eine Vorlage ändert, ersetzt sie. Das steht jetzt im Menü
- **Nach der Abnahme noch behoben**, selbst nachgestellt, nicht noch einmal vom Prüfer angesehen: B als neue Taste lässt die Markierung stehen
  (Test vorher rot), eine schon vor dem Menü gehaltene Maustaste schwingt nicht (gemessen), der Hinweis zur eigenen Belegung nennt auch das Schwingen,
  `einrichten.sh` räumt Reste eines abgebrochenen Lesens weg und zeigt den Fehlertext auch bei großem Protokoll

## M5, geprüft (selbst ausgeführt, 27.12.2026)
- **Durchgespielt:** 2/0, 2/1, 2/2, 2/4, 2/5 und 3/0 (3/0: die Linse mit Testbefehlen für den Winkel)
- **Angespielt**, also angesprungen, Vorspann, Figur spielbar, mit dem Testbefehl beendet, Ergebnis, zurück im Unterschlupf: 3/1, 3/2, 4/0, 4/1, 4/2,
  4/3, 4/5, 5/0, 6/0, 6/1, 6/2, 6/3, 7/0, 7/1, 8/0. 3/5 geht nach der ersten Truhe planmäßig mit dem Endgegner weiter, dessen Ende ist nicht gesehen.
  6/5 springt nach 7/2; 7/2, 7/3, 1/3, 1/4 und 1/5 sind Filmszenen (1/4 und 1/5 nur den Anfang gesehen). **Nicht geprüft: ob die Rätsel dieser Level lösbar sind**
- **Schluss:** 8/1 mit dem Testbefehl beendet, Ergebnis, Abspann (8 min, 30 FPS) bis zum Ende, danach das Nachspiel im Unterschlupf (9/3)
- **Testbefehl** „Finish this level now“ unter F10 → DEBUG (`ROOM=FFFF` in `tools/live.py`). Die erste Fassung beschädigte in 7/2, 7/3 und 8/1 den
  Speicher und führte einmal zum Absturz im Bluetooth-Teil (`802E0C50`). Nach der Korrektur 8/1 ohne Speicherwarnung;
  die Sperre in 7/2 und 7/3 hat der Prüfer ausprobiert. Der Befehl gilt nur noch für das Level, in dem er gegeben wurde: Vorher blieb er im
  Unterschlupf hängen und beendete das nächste gestartete Level. Danach geprüft: in 9/0 verworfen, 3/0 blieb offen und ließ sich normal beenden
- **Gesten:** Stand je Art in `GESTEN.md`. Neu im Spiel bestätigt mit Maus und Gamepad: quer halten und drücken (5/0), Geschütz (7/0).
  Balancieren ging mit dem Gamepad gar nicht (Befund des Prüfers), jetzt LT und L3 mit dem linken Stick, gemessen gleich wie die Maus; der Seiltanz
  in 8/0 selbst ist nicht gespielt. Säge am Gamepad neu bestätigt: Baum in 1/2 mit dem rechten Stick gefällt
- **Shader-Vorrat:** 7.502 statt 3.286 Rezepte, aus allen Testläufen. Start bis ins Spiel im Testlauf rund 34 s mit Vorspulen und Sprung,
  die reine Bauzeit des größeren Vorrats ist nicht gemessen
- **Töne der Fernbedienung** kommen aus den PC-Lautsprechern (vorher verworfen). Gemessen an der Glocke in 3/0: 6000 Werte je Sekunde (150 Pakete
  zu 40), oberes Halbbyte zuerst. Pegel −26 dB gegen −14,5 dB des Spiels, durch sie praktisch keine Übersteuerung (Prüfer: 8 Werte mehr in 860 s). Eine Lücke von 30 ms beim Öffnen der Pause
  steckt schon im Spielton. Regler „Wii Remote speaker“ (70 %) und Auswahl „Wii Remote sounds“ (Automatic / Always PC speakers) unter SOUND.
  „Automatic“ nimmt die echte Fernbedienung, sobald eine verbunden ist. **Nicht geprüft:** Klang nach Gehör, echte Fernbedienung
- **Telefon in 6/2** (Hörer ans Ohr, auflegen) mit Maus und Gamepad im Spiel bestätigt
- **Windows:** gebaut (`tools/build_windows.sh`) und unter Wine 11.23 gestartet (`tools/run_windows_test.sh`): Warnhinweis, Speichermenü, Ladebild,
  Sprung nach 7/0 mit Dialog, 30 FPS im Spiel, Grafik über Vulkan (Direct3D meldete unter Wine Fehler). Ton gab das Programm aus (vom Nutzer gehört).
  **Nicht auf echtem Windows getestet**, dort auch keine Eingabegeräte

## Offen aus M5
- Seiltanz in 8/0 nicht gespielt; echtes Windows, echte Fernbedienung, Klang nach Gehör; ob jedes Rätsel ab 3/1 lösbar ist

## M4, geprüft (selbst ausgeführt, 27.12.2026)
- **Setup-Menü** nach dem Vorbild von MadWorldRecomp, vor dem Spielstart (mit „PLAY“, abschaltbar) und mit F10 im Spiel. Seiten GAME, GRAPHICS,
  SOUND, CONTROLS, DEBUG. Titellogo wird zur Laufzeit aus `files/opening.bnr` der eigenen Disc gelesen. Mit Maus und Pfeiltasten bedient,
  nicht mit dem Gamepad. SMAA, FSR 1 und Schärfen sind übernommen, hier aber noch nicht im Bild verglichen
- **Sprache:** Auswahl unter GAME (Deutsch, Englisch, Französisch, Italienisch, Spanisch), sonst die des Rechners. Deutsch gesehen: Warnhinweis,
  Speichermenü, Dialog, Ladebild. Die anderen Sprachen und Hinweisbilder in den Stufen nicht angesehen
- **Belegung** der nachgebildeten Fernbedienung unter CONTROLS: 29 Aktionen (davon 7 für den Nunchuk, ohne Voreinstellung), je zwei Tasten oder Maustasten (auch Rad) und eine Gamepad-Taste,
  dazu Zugweite je Schwung und Grad je Radraste. Mit echten Ereignissen geprüft: Taste, Mittelklick, linke Maustaste, Rad und Escape belegt,
  doppelte Belegung wird frei, übersteht den Neustart, wirkt im Spiel
- **Erstes Level zu Ende gespielt** (1/1 und 1/2, deutsch): Kiste, Schirm (Taste 2), Schirm wegwerfen, freischütteln, Tausendfüßler, Säge,
  Baumbrücke, Geist, Truhe, „Abschnitt abgeschlossen!“, Barbaros, Unterschlupf, Karte mit „Abgeschlossen“ und „Neu“. Mit Testbefehlen und echten
  Tasten gemischt; auch das Scheitern (Zeit abgelaufen) führt richtig zum Neustart. Einstieg per Stufensprung nach 1/1
- **Fortschritt übersteht den Neustart:** automatisch gespeichert beim Betreten des Unterschlupfs, danach neu gestartet: Spielzeit 00:24:02,
  Einstieg im Unterschlupf (Stand `work/run/nand_level1`)
- **Gesten mit der Maus** (echte Ereignisse, nur Zeiger teils aus dem Testskript): links halten und hoch/runter ziehen = Hebel, Säge und Schütteln.
  Tasten: E schütteln, R bimmeln, 2 Schirm, F stoßen. Drehen ist für die Säge nicht nötig
- **Gesten mit dem Gamepad** (Test-Gamepad im Programm, `WIICOMPILED_TEST_PAD=1`, echter Weg über SDL): linker Stick = Zeiger, A = Süd,
  B = RT (umsehen), Ost schütteln, West bimmeln, sägen (bis zum gefällten Baum, damals LT, seit M5 rechter Stick), RB = Taste 2 (Schirm auf), Schirm mit A und linkem Stick
  aus dem Symbol ziehen („Ja! 500/500“), rechter Stick nach unten = Hebel (Luke auf). In 1/1 und 1/0 setzte teils das Testskript den Zeiger.
  Der Prüfer hat 1/0 bis zur Truhe in 1/2 am Stück nur mit dem Test-Gamepad gespielt. Echtes Gerät: ungeprüft
- **Bild gegen Dolphin** (2609b, beide 854×480, einfache Auflösung, Englisch, `tools/dolphin_lauf.sh`, `tools/bildvergleich.py`): Titel, Menüs,
  Unterschlupf, Karte, Flugzeug, Dschungel mit Wasserfall, See mit Flugzeugwrack, Bild im Bild, Truhe nebeneinander, kein sichtbarer Unterschied.
  Wasserfall im Mittel 108,4/130,3/110,1 gegen 108,4/130,4/110,5. Ähnlichste Bilder: Abweichung im Median 2,5 (Flugzeug) und 4,9 (Dschungel,
  zufällige Gischt) von 255. Freier Fall (1/1) vom Prüfer verglichen, Median 3,7. Nicht verglichen: höhere Auflösungen, Ton
- **Tempo gegen Dolphin:** harte Schnitte der Anfangsszene liegen in zwei Mitschnitten (50 und 55 s) immer 6,4 s auseinander, auf 0,4 s genau
  (38,8→45,2, 20,8→27,2, 30,0→36,4, 38,0→44,4). Der feste Abstand entsteht beim Laden: wir 4 s, Dolphin 10 s (vermutlich Discgeschwindigkeit)
- **Spielstand passt zu Dolphin:** Dolphin liest unsere Datei, gleiche Werte (00:24:02, 3)

## Offen aus M4
- **Ein Absturz im Bluetooth-Teil des SDK, Ursache offen** (Prüfer, einmal gesehen): Sprung nach 0 aus `802E09E4` (`bta_hh_sm_execute`), davor Lesen über
  einen Nullzeiger. Der Lauf war 33 s angehalten (SIGSTOP) und wurde im selben Moment beendet, der Spielstand war schon geschrieben. Vermutet: Zeitsprung
  oder Abbruch. Falls der Zeitsprung es ist, könnte auch der Ruhezustand des Rechners ihn auslösen. Nachstellversuch
  ohne Absturz: in 1/2 zweimal 35 s und einmal 70 s angehalten, danach liefen beide Läufe weiter und nahmen Eingaben an
- Echtes Gamepad und echte Wiimote, Ton und höhere Auflösungen gegen Dolphin

## Wünsche des Nutzers für später
- **Anleitungsbilder für Maus und Tastatur** (27.12.2026): Wo das Spiel die Wii-Fernbedienung zeigt („Halten der Wii-Fernbedienung“, Figur oben
  rechts, Knöpfe A, B, 1, 2 und −), soll die eigene Belegung stehen, zum Beispiel „E halten“ statt Schütteln. Erst Level 1 und Gesten.
  Fundorte: `/Movie/Remocon` (je Stufe und Gegenstand ein Modell), Texte mit `<B:n>` in `Message/msg*.dat` (`tools/msg.py`)

## M3, geprüft (selbst ausgeführt, 27.12.2026)
- **Zeiger:** liegt genau unter der Maus (Abweichung höchstens 0,005 der halben Bildbreite, `tools/pointer_probe.py`)
- **Bis ins erste Level** ohne Sprung (Stufe 1/0 → 1/1). Menüs, Dialoge, „B halten und Zeiger bewegen“, Kamerasymbol und der Hebel mit
  echten Mausereignissen (`tools/live.py`, `ML`, `MR`, `MZU`), in mehreren Läufen; der Prüfer kam nur mit der Maus durch die Luke bis 1/1.
  Der Nutzer hat 4,5 min mit der Maus gespielt
- **Hebel:** links halten und nach unten ziehen („Smart! 5000/5000“ mit Testbefehl `SWDOWN`, mit der Maus geht die Luke auf). Andere Gesten folgen in M4
- **Speicherstand** übersteht einen Neustart (Prüfer: Stand nach Stufe 1/5 mit 00:28:19 wieder da; `nand_m3` selbst enthält keinen Fortschritt).
  Offen: ob ein regulär beendetes Level einen Neustart übersteht (M4)
- **Stufensprung:** F10 → Debug, 34 Ziele. Alle angesprungen; 09_02 und 99_99 liegen nur in Teilen auf der Disc, stürzen beim Laden ab und
  stehen nicht in der Liste. Nur die ersten rund 20 Spielsekunden je Stufe gesehen, nicht gespielt
- **Shader-Vorrat:** 3.286 Rezepte aus allen Stufen (nur Grafikzustände), vor dem ersten Spielbefehl kompiliert, mit Balken.
  Kaltstart ohne Treiberspeicher auf vier Kernen: 2.981 Shader in 9,2 s. Der Prüfer fand beim Spielen
  97 weitere, schon weit vor Stufe 1/1; sie sind nachgetragen. Neue Stellen bringen weiter neue Shader, dann wartet das Bild kurz
- **Ton:** 60 s Mitschnitt hinter dem Mischer ohne Aussetzer; an der echten Ausgabe (PipeWire, stumm) kein Leerlauf und kein verworfener Block.
  Der Nutzer hat ihn beim Spielen gehört und nichts bemängelt

## M3, behoben
| Fehler | Wirkung |
|---|---|
| DVD-Rückrufe nahmen die Register des Hauptfadens, auch wenn gerade ein Ton-Rückruf lief | Stapel überschrieben, Spiel stand nach dem Intro im Schwarzbild. Dieselbe Stelle gibt es vermutlich in MadWorldRecomp |
| Tonausgabe ohne Vorrat: einmal leer, blieb sie am Rand | 3,7-ms-Lücken bei zu schnell abnehmendem Gerät; jetzt 40 ms Vorrat |
| Mausklicks unter einem Bildtakt gingen verloren | kurze Klicks (Touchpad) ohne Wirkung; jetzt mindestens 80 ms |

## Offen aus M3
- Rückmeldung des Nutzers nach 4,5 min Spiel mit Maus und Ton (27.12.2026): „okay“, Rest „super“. Eine gute Voreinstellung für 1 und 2
  sucht er selbst über das Setup-Menü; seine Belegung wird dann zur Voreinstellung
- Bei stummem Testtreiber (`dummy`) melden Läufe „output ran dry“ und „output queue full“: der Treiber nimmt den Ton nicht genau im Takt ab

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
- Bei 854 × 480 ist die rechte Pixelspalte schwarz
- Systemschrift fehlt. Ob das Spiel sie irgendwo sichtbar braucht, ist offen. Dolphins freie Ersatzschrift wäre möglich, Lizenz vorher prüfen
- Die nachgebildete Fernbedienung hat einen Nunchuk, das Spiel braucht keinen. Echte Wiimote ungetestet
- Zum Testen: kein fertiger Debug-Modus gefunden (Stufensprung selbst gebaut, siehe M3)
- `tools/find_mmio.py` nennt 42 Funktionen mit Hardwarezugriff ohne Ersatz (Fehlerbildschirm, Debugger, Herunterfahren, GameCube-Pad …).
  Läuft eine davon, bricht das Spiel mit Meldung ab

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
- Die Tests laufen nur unter Linux. Die Windows-Fassung ist nur unter Wine gestartet
