# Zack & Wiki Recomp

Native PC-Version von *Zack & Wiki: Quest for Barbaros' Treasure* (Wii, Europa, `RTZP08` Revision 0) per statischer Rekompilierung.
Kein Emulator. **Dieses Repo enthält keine Spieldaten und keinen übersetzten Spielcode**, nötig ist die eigene Disc.

## Einrichten (Linux)

```bash
./einrichten.sh
```

Das Skript nennt zuerst fehlende Programme samt Installationsbefehl, fragt dann nach der Disc und baut das Spiel. Es installiert nichts im System.
Gelesen werden ISO, WBFS, RVZ, WIA, CISO, GCZ, NFS (ungetestet), NKit und entpackte Ordner; nur die europäische Fassung.
Nötig sind Internet für die Quellen, etwa 8 GB Platz und etwas Geduld. Bricht es ab, macht der nächste Aufruf dort weiter.
`--menue` legt einen Eintrag im Startmenü des Rechners an, `--help` zeigt alles Weitere.

Spielen: `tools/run_game.sh`. Spielstand und Einstellungen liegen in `work/run`.

Windows: bisher nur unter Linux gebaut (`tools/build_windows.sh`), auf echtem Windows ungetestet. Fertige Pakete kommen mit M9.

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

## Mehr

Plan `PLAN.md`, Stand `STATUS.md`, alle Gesten `GESTEN.md`, fremde Bestandteile `THIRD_PARTY.md`. Engine: GPL-3.0 (Wiicompiled).
