# Zack & Wiki Recomp

Native PC-Version von *Zack & Wiki: Quest for Barbaros' Treasure* (Wii, Europa, `RTZP08` Revision 0) per statischer Rekompilierung.
Kein Emulator. **Dieses Repo enthält keine Spieldaten und keinen übersetzten Spielcode**, nötig ist die eigene Disc.

## Fertige Pakete (Windows, Linux, Steam Deck)

AppImage und Windows-ZIP enthalten Laufzeit, Übersetzer und Compiler, aber nichts aus dem Spiel. Beim ersten Start die eigene Disc-Datei auswählen,
dann baut das Paket das Spiel auf dem eigenen Rechner (etwa eine bis zehn Minuten, 6 GB Platz, kein Internet).
Anleitung für Spieler samt Steam Deck, Voraussetzungen und Ablageort: [LIESMICH.txt](tools/paket/LIESMICH.txt).
Unter Windows sind sie nur mit Wine geprüft, auf einem echten Steam Deck noch gar nicht.

Selbst bauen, erst nach `tools/build_game.sh` (Voraussetzungen stehen in den Dateiköpfen, Ergebnis in `work/paket`):

```bash
tools/paket/linux.sh
```

```bash
tools/paket/windows.sh
```

Das fertig gebaute Spiel enthält Teile der Disc und darf nicht weitergegeben werden.

## Aus dem Quelltext einrichten (Linux)

```bash
./einrichten.sh
```

Das Skript nennt zuerst fehlende Programme samt Installationsbefehl, fragt dann nach der Disc und baut das Spiel. Es installiert nichts im System.
Gelesen werden ISO, WBFS, RVZ, WIA, CISO, GCZ, NFS (ungetestet), NKit und entpackte Ordner; nur die europäische Fassung.
Nötig sind Internet für die Quellen, etwa 8 GB Platz und etwas Geduld. Bricht es ab, macht der nächste Aufruf dort weiter.
`--menue` legt einen Eintrag im Startmenü des Rechners an, `--help` zeigt alles Weitere.

Spielen: `tools/run_game.sh`. Spielstand und Einstellungen liegen in `work/run`.

Das Bild mit der Handschlaufe beim Start wird übersprungen, abschaltbar unter F10 → SPIEL.

## Steuerung

Menü: F10 oder beide Sticks drücken. Dort lassen sich zwei Vorlagen wählen und alle Tasten ändern.

| | Vorlage „Ziehen mit A“ | Vorlage „Bewegungstaste“ | Gamepad (beide) |
|---|---|---|---|
| Zeigen, A, B | Maus, links, rechts | Maus, links, rechts | linker Stick, A, RT |
| Schwingen | links halten und ziehen | Mitte oder Strg halten, schnell ziehen | rechter Stick |
| Neigen | Strg halten, Maus bewegen | Mitte oder Strg halten, langsam ziehen | L3 oder LT halten, Stick |
| Drehen | Mausrad | Q und E, Mausrad | wie Neigen, seitlich |
| Schütteln | E | Umschalt | B |

Hat Zack etwas in der Hand, zeigt das Spiel oben rechts die passenden Tasten statt der Wii-Fernbedienung (abschaltbar unter STEUERUNG).

## Mods und HD-Texturen

Jeder Mod ist ein Ordner in `work/mods`, an- und abschaltbar unter F10 → MODS:

- `work/mods/NAME/textures/`: Ersatztexturen (DDS oder PNG, Namen wie bei Dolphin), wirken sofort
- `work/mods/NAME/files/`: Dateien an derselben Stelle wie auf der Disc, wirken ab dem nächsten Start. Auch Riivolution-Pakete (`riivolution/*.xml`) gehen

HD-Texturen entstehen aus der eigenen Disc auf dem eigenen Rechner (4-fach, KI-Modell Real-ESRGAN, etwa 10 Minuten, 5 GB).
Nötig sind die Flatpak-Anwendung [Upscaler](https://flathub.org/apps/io.gitlab.theevilskeleton.Upscaler), g++ und Python mit numpy, Pillow und xxhash:

```bash
python3 tools/hd_texturen.py
```

Den vollen Gewinn zeigt das Paket ab Auflösung 2x (F10 → BILD).
Das Ergebnis ist Spielinhalt und darf nicht weitergegeben werden.

## Mehr

Plan `PLAN.md`, Stand `STATUS.md`, alle Gesten `GESTEN.md`, fremde Bestandteile `THIRD_PARTY.md`. Engine: GPL-3.0 (Wiicompiled).
