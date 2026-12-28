<div align="center">

<img src="tools/paket/symbol.svg" width="150" alt="Schatzkarte mit rotem Kreuz">

# Zack & Wiki Recomp

**Der Schatz von Barbaros, nativ auf dem PC.**<br>
Kein Emulator: Der Code des Wii-Spiels wird in ein echtes PC-Programm übersetzt.

![Windows](https://img.shields.io/badge/Windows-10_|_11-5a2f12)
![Linux](https://img.shields.io/badge/Linux-AppImage-5a2f12)
![Steam Deck](https://img.shields.io/badge/Steam_Deck-geplant-a86a2c)
![Lizenz](https://img.shields.io/badge/Lizenz-GPL--3.0-c4251a)

[Loslegen](#loslegen) · [Steuerung](#steuerung) · [Mods und HD](#mods-und-hd-texturen) · [Stand](#stand) · [Selbst bauen](#selbst-bauen)

</div>

> [!IMPORTANT]
> **Hier ist nichts aus dem Spiel enthalten**, weder Spieldaten noch übersetzter Spielcode. Du brauchst deine eigene Disc von
> *Zack & Wiki: Quest for Barbaros' Treasure* für die Wii, **europäische Fassung** (`RTZP08`, Revision 0). Andere Fassungen werden abgelehnt.

## Was es kann

| Funktion | Was du davon hast |
|---|---|
| 🎯 **Zeigen statt Fuchteln** | Mit Maus und Tastatur oder Gamepad spielbar, alles frei belegbar |
| 🖼️ **Scharfes Bild** | Höhere Auflösung, Kantenglättung (SMAA), FSR 1, 16:9, 21:9 und 4:3 |
| ⚡ **Flüssig** | Zwischenbilder bis zur Bildschirmrate, das Spieltempo bleibt das Original |
| 🧭 **Passende Hinweise** | Die Erklärbilder zeigen deine Tasten statt der Wii-Fernbedienung |
| 🏴‍☠️ **Eigenes Menü** | Im Piratenlook oder schlicht, mit Maus, Tastatur oder Gamepad |
| 🧩 **Mods** | An- und abschaltbar im Menü, dazu HD-Texturen aus der eigenen Disc |
| 🌍 **Fünf Sprachen** | Deutsch, Englisch, Französisch, Italienisch, Spanisch |

## Loslegen

<img src="docs/bilder/einrichten.png" align="right" width="430" alt="Startfenster beim ersten Einrichten">

1. **Paket holen.** Windows: ZIP ganz entpacken und `ZackWiki.exe` starten. Linux: AppImage ausführbar machen und starten.
2. **Disc-Datei auswählen** oder ins Fenster ziehen: ISO, WBFS, RVZ, WIA, CISO, GCZ, NFS oder NKit.
3. **Kurz warten.** Das Spiel wird auf deinem Rechner gebaut, ohne Internet. Danach startet es sofort.

Der Bau dauert etwa eine bis zehn Minuten und braucht 6 GB Platz.

Voraussetzungen, Steam Deck und Ablageorte stehen in der [Anleitung für Spieler](tools/paket/LIESMICH.txt).
Fertige Pakete gibt es noch nicht zum Herunterladen, bis dahin hilft [Selbst bauen](#selbst-bauen).

<br clear="right">

> [!WARNING]
> Das fertig gebaute Spiel enthält Teile deiner Disc. Bitte nicht weitergeben.

## Steuerung

<div align="center">
<img src="docs/bilder/steuerung-maus.png" width="400" alt="Hinweistafel für die Maus"> <img src="docs/bilder/steuerung-pad.png" width="400" alt="Hinweistafel für das Gamepad">
</div>

Das Menü öffnet sich mit **F10** oder durch Drücken beider Sticks. Dort gibt es zwei Vorlagen, und jede Taste lässt sich ändern.

| | Vorlage „Ziehen mit A“ | Vorlage „Bewegungstaste“ | Gamepad (beide) |
|---|---|---|---|
| **Zeigen, A, B** | Maus, links, rechts | Maus, links, rechts | linker Stick, A, RT |
| **Schwingen** | links halten und ziehen | Mitte oder Strg halten, schnell ziehen | rechter Stick |
| **Neigen** | Strg halten, Maus bewegen | Mitte oder Strg halten, langsam ziehen | L3 oder LT halten, Stick |
| **Drehen** | Mausrad | Q und E, Mausrad | wie Neigen, seitlich |
| **Schütteln** | E | Umschalt | B |

Alle Gesten im Einzelnen: [GESTEN.md](GESTEN.md). Eine echte Wii-Fernbedienung ist vorgesehen, aber noch ungetestet.

## Mods und HD-Texturen

Jeder Mod ist ein Ordner in `mods`, schaltbar unter F10 → MODS. Bei den Paketen liegt `mods` neben dem Spielstand, beim Bau aus dem Quelltext in `work/mods`.

| Ordner | Inhalt | Wirkt |
|---|---|---|
| `mods/NAME/textures/` | Ersatztexturen als DDS oder PNG, Namen wie bei Dolphin | sofort |
| `mods/NAME/files/` | Dateien an derselben Stelle wie auf der Disc | ab dem nächsten Start |
| `mods/NAME/riivolution/` | Riivolution-Pakete (`*.xml`) | ab dem nächsten Start |

<details>
<summary><b>HD-Texturen aus der eigenen Disc erzeugen</b></summary>

<br>

Vierfache Auflösung mit dem KI-Modell Real-ESRGAN, auf dem eigenen Rechner. Das dauert etwa 10 Minuten und braucht 5 GB.
Nötig sind ein Bau aus dem Quelltext, die Flatpak-Anwendung [Upscaler](https://flathub.org/apps/io.gitlab.theevilskeleton.Upscaler),
g++ und Python mit numpy, Pillow und xxhash:

```bash
python3 tools/hd_texturen.py
```

Den vollen Gewinn zeigt das Paket ab Auflösung 2x (F10 → BILD). Das Ergebnis ist Spielinhalt und darf nicht weitergegeben werden.

</details>

## Stand

| Bereich | Stand |
|---|---|
| ✅ Spielbar | Vom Titel durch die ersten Level. Durchgespielt: 1/1, 1/2, 2/0, 2/1, 2/2, 2/4, 2/5 und 3/0 (3/0 mit Testhilfe) |
| 🟡 Angespielt | Die übrigen Level bis zum Abspann laden und laufen. Ob dort jedes Rätsel lösbar ist, ist noch nicht geprüft |
| 🟡 Windows | Läuft unter Wine bis zum Titelbild, auf echtem Windows noch ungetestet |
| ⬜ Steam Deck | Bedienung und Paket sind vorbereitet, auf dem Gerät noch ungetestet |

Ausführlich mit allen Messwerten: [STATUS.md](STATUS.md).

## Selbst bauen

Unter Linux mit der eigenen Disc:

```bash
./einrichten.sh
```

Das Skript nennt fehlende Programme samt Installationsbefehl, fragt nach der Disc und baut das Spiel. Im System installiert es nichts.
Nötig sind Internet für die Quellen und etwa 8 GB Platz. Bricht es ab, macht der nächste Aufruf dort weiter. Danach spielen:

```bash
tools/run_game.sh
```

<details>
<summary><b>AppImage und Windows-ZIP bauen</b></summary>

<br>

Beide Skripte laufen unter Linux und prüfen am Ende selbst, dass kein Spielcode im Paket steckt. Voraussetzungen stehen in den Dateiköpfen,
das Ergebnis liegt in `work/paket`. Vorher einmal `tools/build_game.sh`.

```bash
tools/paket/linux.sh
```

```bash
tools/paket/windows.sh
```

</details>

<details>
<summary><b>Wie funktioniert das?</b></summary>

<br>

```mermaid
flowchart LR
    A[Eigene Disc] --> B[Übersetzer]
    B -->|PowerPC zu C++| C[Compiler]
    L[Laufzeit: Grafik, Ton, Eingabe] --> C
    C --> D[Natives PC-Programm]
```

Der Übersetzer macht aus den 13.512 Funktionen des Spiels C++-Code. Die Laufzeit ersetzt die Teile der Wii: Grafik, Ton, Speicher und Fernbedienung.

</details>

## Mehr

[Plan](PLAN.md) · [Entscheidungen](DECISIONS.md) · [Platzhalter im Code](STUBS.md) · [Fremde Bestandteile](THIRD_PARTY.md)

## Lizenz und Dank

[GPL-3.0](LICENSE). Grundlage ist [Wiicompiled](https://github.com/patchzyy/Wiicompiled), die Grafik läuft über Aurora und Dawn.
Alle weiteren Projekte stehen in [THIRD_PARTY.md](THIRD_PARTY.md).

Ein Fanprojekt ohne Verbindung zu Capcom oder Nintendo. *Zack & Wiki* und alle Spielinhalte gehören ihren Rechteinhabern.
