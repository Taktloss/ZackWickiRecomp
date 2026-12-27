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
