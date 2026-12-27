# PLAN: Zack & Wiki nativ für PC (Stand 26.12.2026)

Native Version von *Zack & Wiki: Quest for Barbaros' Treasure* (Wii, Capcom 2007) per statischer Rekompilierung,
aufgebaut wie MadWorldRecomp. Kein Emulator, kein JIT.

Kennzeichnung: **[G]** selbst geprüft, **[L]** aus README oder Notizen fremder Projekte, **[V]** vermutet, **[O]** offen.

**Status: Freigegeben am 26.12.2026, Basis ist Variante A (MadWorld-Engine). Nächster Schritt: M1.**

## 1. Kurzfassung

- Es gibt schon einen Port: [darkuni/zak-wiki-recomp](https://github.com/darkuni/zak-wiki-recomp). Er läuft nur mit der
  **US-Disc**. Vorhanden ist die **EU-Disc**, er ist also nicht direkt benutzbar, aber eine sehr gute Wissensquelle.
- Empfehlung: **die Engine aus MadWorldRecomp übernehmen** und das Spielwissen aus darkunis Projekt auf EU übertragen.
- Einfacher als MadWorld: keine REL- oder RSO-Module, kein Nunchuk-Zwang bekannt, SDK-Namen großteils übertragbar.
- Schwerer als MadWorld: Das Spiel lebt von **Zeiger und Drehbewegungen**. Der Zeiger fehlt unserer virtuellen Fernbedienung noch.

## 2. Ziele

- Linux (Nobara, Vulkan, RX 9070 XT) und Windows x64 gleichwertig, macOS später und als "ungetestet"
- Eigene Disc auswählen, **in jedem gängigen Wii-Format** (Abschnitt 3a), Setup-Menü wie bei Link's Awakening (LASRecomp), auf anderen Rechnern selbst übersetzbar
- **Komplett mit Maus spielbar**, ebenso mit Gamepad und echter Wiimote
- Höhere Auflösung, Kantenglättung, FSR 1, echtes Breitbild, 60/120 FPS und mehr
- HD-Texturen und weitere Verbesserungen als zuschaltbare Mods

**Nicht jetzt:** US- und Japan-Fassung, Android, zeitliches Upscaling (FSR 2 und neuer), neue Inhalte.

**Fehlschlag wäre:** Es sieht schön aus, aber ein Rätsel lässt sich wegen einer Geste nicht lösen.

## 3. Die Disc [G]

| | |
|---|---|
| Datei | `Zack&Wiki_-_Quest_for_Barbaros_Treasure_EU.nkit.gcz` |
| ID / Revision | **RTZP08 (Europa), Revision 0** |
| Spielpartition | Beginn `0x258000`, Daten ab `+0x20000` |
| IOS | 21 |
| `main.dol` | 5.566.464 Byte |
| `main.dol` SHA-1 | `6671dcc213864b2a319c1c7469788f63d79e7df1` |
| `main.dol` SHA-256 | `e6c041e393054df84bf3f5a737560ba22393847e4ed8178c7deea5d7dae72295` |
| Einsprung, r13, r2 | `0x8000403C`, `0x806E9A20`, `0x806ECF40` |
| `.text` | `0x8002B480`, Größe `0x367960` |
| Dateien | 4.371, davon **kein** `.rel`, `.rso`, `.sel`, `.thp` |

Die Fassung wird am Hash der `main.dol` erkannt, nicht am Image.

**Das Format ist ein Sonderfall.** NKit-GCZ ist kein normales GCZ: Der Kopf trägt die Kennung `NKIT v01`, die Spielpartition liegt
unverschlüsselt und ohne Prüfblöcke darin. Wiicompiled nennt GCZ als Eingabe [L], NKit ist nicht getestet [O].
`boot.bin`, `main.dol` und Dateitabelle ließen sich mit einem kleinen Python-Leser sauber lesen, die übrigen Dateien sind ungeprüft.
Weg: eigener kleiner Leser, siehe Abschnitt 3a.

**Dateiarten** (Aufbau noch offen, wo nichts dabeisteht):

| Art | Anzahl | Größe | |
|---|---|---|---|
| `.ssd` | 2.103 | 872 MB | `/snd/stream`, dem Ordner nach gestreamter Ton [V] |
| `.arc` | 111 | 262 MB | Archive |
| `.brres` | 1.026 | 249 MB | Modelle, Texturen, Animationen im Nintendo-Format |
| `.bmp` | 246 | 236 MB | fast alle in `/Layout/bmp` |
| `.mds` | 274 | 154 MB | |
| `.whd` | 61 | 83 MB | |

Gut für HD-Texturen: BRRES ist ein bekanntes Format. `/Movie/Remocon` (156 Dateien) enthält dem Namen nach die Gesten-Hinweise [V].

## 3a. Unterstützte Disc-Formate (Anforderung vom 26.12.2026)

Der Nutzer wählt eine Datei, das Programm erkennt das Format selbst, **am Inhalt und nicht an der Endung**. Umwandeln von Hand ist nie nötig.

| Format | Endungen | Gelesen durch |
|---|---|---|
| ISO | `.iso`, `.gcm` | `nod` [L] |
| WBFS, auch geteilt | `.wbfs`, `.wbf1` … | `nod` [L] |
| RVZ, WIA | `.rvz`, `.wia` | `nod` [L] |
| CISO | `.ciso` | `nod` [L] |
| GCZ | `.gcz` | `nod` [L] |
| NFS (Wii-Spiel aus dem Wii-U-Shop) | `.nfs` | `nod` [L] |
| **NKit 1** | **`.nkit.iso`, `.nkit.gcz`** | **eigener Leser** |
| Entpackter Ordner | `sys/`, `files/` | direkt |

- [`nod`](https://github.com/encounter/nod) (MIT/Apache-2.0) hat eine C-Schnittstelle und liegt in `MadWorldRecomp/ref/nod`.
- **`nod` kennt nur NKit 2**, bei WBFS und CISO. NKit 1, also genau unsere Datei, muss selbst gebaut werden.
- Alle Leser liefern dasselbe: Spielkennung, `main.dol`, Dateitabelle, Dateien. Der Rest des Programms kennt das Format nicht.
- NKit entfernt Fülldaten und Prüfblöcke. Geprüft wird deshalb der Hash der `main.dol`, nie der des Images.
- Das Format ist frei, **die Fassung nicht**: Nur `RTZP08` Revision 0 läuft. Andere Fassungen lehnt das Programm mit klarer Meldung ab.
- Beschädigte oder unvollständige Dateien (fehlendes `.wbf1`, abgebrochener Download) bekommen eine verständliche Meldung.
- Der Leser wird als eigener Baustein gebaut, damit MadWorld ihn später mitnutzen kann.

**Test:** Die Standardformate mit der MadWorld-WBFS, von `nodtool` in die übrigen schreibbaren Formate gewandelt; alle müssen dieselben
Datei-Hashes liefern. NKit 1 mit der Zack-&-Wiki-Datei. NFS bleibt "ungetestet", bis eine echte Datei vorliegt.

## 4. Was es schon gibt

### darkuni/zak-wiki-recomp (MIT, v0.1, letzter Commit 06.11.2026)

- Kommt laut README bis ins Story-Intro, unter Linux nur ohne Fenster getestet [L]. **Kein Nachweis, dass ein Level läuft.**
- Nur `RTZE08` (USA), nur ISO und CISO [L]. Feste US-Adressen in der Laufzeit [G]
- OpenGL 3.3 und SDL2. Menü mit Auflösung, Breitbild, VSync, MSAA, Tempo [L]. Zwischenbilder nicht gefunden
- Maus als Zeiger, Gesten auf Maus, Tasten und Pad, echte Wiimote [L]

**Davon nutzen (MIT, darf in ein GPL-3.0-Projekt, mit Hinweis in `THIRD_PARTY.md`):**
1. `config/symbols.txt`: SDK-Namen
2. Belegung der Gesten (Abschnitt 7)
3. Drei Befunde aus `NOTES.md` [L], die uns sonst Tage kosten:
   - Das Spiel führt **drei Bildpuffer**, einer davon wird nie gezeigt. Wer jede Kopie anzeigt, bekommt Flackern oder Schwarz.
     Gezeigt werden muss der Puffer, den VI gerade ausgibt.
   - Der Scissor-Versatz (BP `0x59`) verschiebt auch den Viewport. Sonst sitzen die Balken der Szenen eine Zeile daneben.
   - 13 Funktionen haben zwei Einsprünge und müssen in der Funktionsliste getrennt werden.

**Nicht übernehmen:** `src/gen`. Das ist übersetzter Spielcode.

### Weitere Vorbilder (liegen schon in `MadWorldRecomp/ref/`)

| Projekt | Wofür |
|---|---|
| NewSuperPaperBros (Wiicompiled) | **Zeiger auf Maus und Stick**, HD-Texturen, Mods, Linux-Launcher |
| wiiparty-recomp | virtuelle Wiimote mit Maus, Lautsprecher-Ton, HOME-Menü |
| LASRecomp | Startmenü |
| wii-recomp (Zontex) | Plan B |

## 5. Entscheidung: welche Basis?

| | A: MadWorld-Engine (**empfohlen**) | B: Fork von darkuni | C: Port mit US-Disc nutzen |
|---|---|---|---|
| Erstes Bild | später, SDK neu zuordnen | früher, Adressen auf EU umstellen | sofort |
| Rechengenauigkeit | 199.322 CPU-Vergleiche bestanden | nicht nachgewiesen | wie B |
| Grafik | Aurora: Vulkan, D3D12, Metal | OpenGL 3.3 | OpenGL 3.3 |
| Zwischenbilder, Overlay | vorhanden | nur Menü | nur Menü |
| Eigene Vorarbeit | alle MadWorld-Korrekturen gelten mit | keine | keine |
| Problem | Zeiger fehlt | zwei Engines zu pflegen, wenig getestet | passende Disc fehlt |

**A**, weil jede Korrektur beiden Spielen hilft und FPS, Auflösung und Mods nur einmal gebaut werden.
**B bleibt Plan B**, falls M2 nach drei ernsthaften Versuchen kein Bild liefert.

Folge: Das Projekt steht unter **GPL-3.0**.

**Engine-Übernahme:** Kopie von `MadWorldRecomp/engine/wiicompiled` (Stand `78174c2`) samt `patches/aurora`. Reine
MadWorld-Eingriffe dürfen hier nicht aktiv sein: `effect_table.cpp`, `loading_screen.cpp`, `frame_wait.cpp`, `debug_rooms.cpp`,
`ExceptionTransferControl_MadWorld`, `kMadWorldModule`. Allgemeine Korrekturen gehen in beide Projekte und in den Skill `wii-recomp`.
Eine gemeinsame Engine als eigenes Repo lohnt sich, sobald beide Spiele laufen, vorher nicht.

## 6. Symbole USA → Europa [G]

decomp-toolkit findet 13.780 Funktionen in der EU-Fassung, die US-Liste enthält 13.816.
**13.636 davon stehen in gleicher Reihenfolge mit gleicher Größe.** Dazwischen liegen 122 abweichende Stellen, eine davon ist
ein Block von 27 Funktionen, der in Europa fehlt (US ab `0x8003082C`).

2.114 US-Namen lassen sich so übertragen. Gegenprobe: 363 dieser Funktionen haben auch in der EU-Liste einen Namen, 320 stimmen
überein. Die ersten zehn Abweichungen waren alle Namen, die nur die Adresse enthalten (`dtor_800…`), also keine Widersprüche.

| Funktion | USA | Europa |
|---|---|---|
| `KPADRead` | `8031A378` | `8031A428` |
| `KPADInit` | `8031AA90` | `8031AB40` |
| `WPADProbe` | `803094E4` | `80309594` |
| `WPADSetDataFormat` | `803096F0` | `803097A0` |
| `WPADControlSpeaker` | `8030A380` | `8030A430` |
| `VIConfigure` | `8029F29C` | `8029F270` |
| `VIWaitForRetrace` | `8029EE00` | `8029EDD4` |
| `GXCopyDisp` | `802B5EB8` | `802B5E98` |
| `SCGetAspectRatio` | `802D6D78` | `802D6E28` |
| `SCGetLanguage` | `802D6EA0` | `802D6F50` |
| `OSLoadContext` | `8028C540` | `8028C4B4` |

Gleiche Größe ist ein Indiz, kein Beweis. Vor jeder Ersatzfunktion den Code ansehen: Bei MadWorld war `NANDMoveAsync` als
`NANDGetLength` zugeordnet, Speichern hing deshalb.

## 7. Steuerung: das Herzstück

**Weg:** die virtuelle Fernbedienung aus MadWorld ausbauen, also echte Bluetooth-Berichte erzeugen. `KPADRead` des Spiels rechnet
Zeiger, Neigung und Beschleunigung dann selbst. darkuni ersetzt stattdessen `KPADRead` ganz, das bleibt der Ausweichweg.

Fehlt in `virtual_remote.cpp`:
1. **Zeiger:** Er steht fest in der Bildmitte. Nötig sind zwei Lichtpunkte der Sensorleiste, aus der Mausposition berechnet.
2. **Haltung:** ruhige, stufenlose Drehung und Neigung über die Schwerkraft, nicht nur kurze Schwünge.
3. **Lautsprecher:** Töne auf PC-Boxen oder Pad ausgeben, statt sie zu verwerfen. Ob das Spiel ihn nutzt: [O]

**Vorschlag für die Belegung** (Gesten nach darkuni, alles frei änderbar):

| Wii | Maus/Tastatur | Gamepad |
|---|---|---|
| Zeiger | Maus | linker Stick, wahlweise Gyro |
| A / B | links / rechts | A / B oder RT |
| Drehen, Neigen | mittlere Taste oder Strg halten + Maus, oder Q/E, R/F | rechter Stick |
| Stoßen, Ziehen | Mausrad | [O] |
| Schütteln | Umschalt | LT |

- **Gestenliste zuerst:** `/Movie/Remocon` auswerten und jede Geste samt Level in `GESTEN.md` eintragen. Jede braucht eine
  bequeme Belegung für Maus **und** Gamepad.
- Einblendung zeigt die PC-Taste statt der Wii-Geste.
- Hilfen, einzeln schaltbar: Einrasten bei Drehungen, Halten statt Schütteln, größeres Zeitfenster.

## 8. Bild und Bildrate

- **Erst messen:** Spielschritte pro Sekunde im Original und in Dolphin, 50 oder 60 Hz. Alles [O].
  Tempo nie an der FPS-Anzeige ablesen. Vorher `find_spin_loops.py` über die `main.dol` laufen lassen.
- **Zwischenbilder** als Standard: Spiellogik im Originaltakt, Bild frei bis zur Monitorfrequenz. Der Zeiger wird **jedes** Bild neu
  gezeichnet, sonst fühlt sich die Maus träge an.
- **Breitbild:** Das Spiel fragt `SCGetAspectRatio` ab, hat also vermutlich einen 16:9-Modus [V]. Ultrawide erst danach. Zeiger
  und Bild müssen in jedem Format genau zusammenpassen.
- **Auflösung** 1x bis 8x, MSAA/SMAA, FSR 1.
- **HD-Texturen:** Dump, eigenes KI-Upscaling, `/Layout/bmp`, Schrift und Rätselhinweise getrennt behandeln.

## 9. Meilensteine

Jeder endet mit einer Abnahme durch den unabhängigen Prüfer (`.claude/agents/pruefer.md`).

| | Inhalt | Abgenommen, wenn |
|---|---|---|
| **M0** | Untersuchung | dieser Plan freigegeben ist |
| **M1** | Repo, Disc-Leser für alle Formate, Funktionsliste, Übersetzung | `main.dol` vollständig übersetzt und kompiliert, CPU-Tests grün, Formattest aus Abschnitt 3a bestanden, alle 4.371 Dateien entpackt und stichprobenweise gegen Dolphin verglichen |
| **M2** | SDK-Zuordnung, Start | Sicherheitshinweis, Capcom-Logo und Titel ohne Flackern, 5 Minuten ohne Absturz |
| **M3** | Zeiger, Ton, Speichern, Menüs, Stufensprung zum Testen im F10-Menü und eigener Shader-Vorrat, der vor dem Spielstart mit Fortschrittsanzeige kompiliert wird (Wünsche des Nutzers, 27.12.2026) | mit echter Maus bis ins erste Level, Spielstand übersteht Neustart |
| **M4** | Erstes Level komplett | Schatztruhe geöffnet, alle Gesten darin mit Maus und Pad, Bild und Tempo gegen Dolphin verglichen |
| **M5** | Ganzes Spiel | jedes Level angesprungen, angespielt und beendet (durchgespielt 2/0 bis 2/5 und 3/0, der Rest mit dem Testbefehl „Finish this level now“), jede Gestenart mit Maus und Gamepad im Spiel bestätigt oder gemessen gleich (Entscheidung des Nutzers), Abspann gesehen, Linux und Windows |
| **M6** | Startmenü und Overlay | Einrichtung auf einem fremden Rechner klappt; zweite Steuerungsvorlage wählbar; Menü im Piratenlook, zweites Design wählbar, immer nur ein markierter Eintrag, auf 21:9 in der Mitte; Erklärbilder zeigen die gewählte Steuerung; alles ohne Maus und Tastatur bedienbar (Steam Deck) |
| **M7** | Bild und Bildrate | Rätsel und Tempo bei 30, 60 und 120 FPS identisch |
| **M8** | Mods, HD-Texturen | Paket an/aus im Spiel, ohne Ruckler |
| **M9** | AppImage, Windows-ZIP, Anleitung | Paket enthält nachweislich keinen Spielcode; auf einem Steam Deck gestartet und gespielt |

Erst originalgetreu, dann schöner.

### Schritte in M1

1. Git-Repo, `.gitignore`, `tools/check_repo.py` aus MadWorld als Hook. Das Image ist schon durch `*.gcz` und `*.nkit*` abgedeckt.
2. `CLAUDE.md`, `STATUS.md`, `DECISIONS.md`, `STUBS.md`, `THIRD_PARTY.md` und die Agenten aus MadWorld anpassen. Die RSO-Rolle entfällt.
3. Disc-Leser: zuerst NKit 1 (eigene Datei), dann `nod` für alle übrigen Formate. Ausgabe nach `work/disc/`, Hash prüfen, Formattest.
4. Funktionsliste mit `dtk dol split`, danach die 13 Doppel-Einsprünge und einzelne `blr`-Funktionen ergänzen.
5. `projects/rtzp08/recomp.yml` anlegen, übersetzen, alles kompilieren, CPU-Tests.
6. Symbolabgleich als Werkzeug `tools/map_us_eu.py`, Ergebnis nach `projects/rtzp08/sdk_map.txt`.

## 10. Risiken

| Risiko | Gegenmittel |
|---|---|
| Übersetzung der EU-`main.dol` scheitert an einzelnen Stellen (**noch nicht getestet**) | erster Schritt in M1, bevor mehr Arbeit hineinfließt |
| Gesten fühlen sich mit Maus schlecht an | ab M3 selbst spielen lassen, nicht nur Testskripte |
| Drei Bildpuffer vertragen sich nicht mit Auroras Anzeige | in M2 zuerst prüfen, Verhalten aus darkunis Notizen nachbauen |
| Laufzeit steckt voller Mario-Kart- und MadWorld-Adressen | Regionstabelle neu erzeugen, unbekannte Adressen laut abbrechen lassen |
| Port lädt schneller als die Disc, Reihenfolgen kippen | bei seltsamen Fehlern mit 8 MB/s gegenprüfen |
| Zwei Recomp-Projekte gleichzeitig | Engine-Änderungen klein halten, sofort in beide übernehmen |

## 11. Arbeitsregeln

Wie MadWorldRecomp, das Wichtigste:
- Skill **`wii-recomp`** (`~/Projects/claude-skills`) bei jeder Aufgabe laden, `fehlerfaelle.md` zuerst lesen, neue allgemeine Befunde nachtragen
- "Kompiliert" heißt nicht "läuft". Jeder Punkt in `STATUS.md` ist geprüft, vermutet oder offen
- Übersetzten Code nie von Hand ändern. Jeder Stub meldet sich und steht in `STUBS.md`
- Nie ins Repo: Disc, Spieldateien, Texturen, Schlüssel, übersetzter Spielcode
- Höchstens 4 Kerne (`taskset -c 0-3 nice -n 15`)
- Nach drei erfolglosen Versuchen stoppen und Befunde aufschreiben

## 12. Startprompt für Claude Code

In `~/Projects/ZackWickiRecomp` starten:

```text
Lies PLAN.md vollständig und lade den Skill wii-recomp (~/Projects/claude-skills/skills/wii-recomp).
Der Plan ist freigegeben, Basis ist Variante A. Beginne mit M1.

Vorlage ist ~/Projects/MadWorldRecomp: Aufbau, Werkzeuge, Agenten und Engine von dort übernehmen,
dort aber nichts ändern. Lies vorher dessen CLAUDE.md, STATUS.md und DECISIONS.md.

Zuerst nur zwei Dinge: den Leser für meine .nkit.gcz und einen Übersetzungslauf der main.dol.
Zeig mir das Ergebnis (Anzahl Funktionen, unbekannte Befehle, Fehler), bevor du weiterbaust.
Danach M1 zu Ende bringen, samt aller Disc-Formate aus Abschnitt 3a, vom Prüfer abnehmen lassen und vor M2 auf mein OK warten.
```
