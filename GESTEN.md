# GESTEN

Alle Bewegungen des Spiels, aus seinen eigenen Hinweisfilmen (`/Movie/Remocon`, 156 Dateien) und Hilfetexten
(`AGITO_RIM_MES_…`). Ansehen: `python3 tools/hinweise.py`, Bilder dann in `work/hinweise`. In der Kennung ist die dritte Zahl
unter 10 ein Gegenstand in der Hand, ab 10 ein festes Objekt der Stufe.

**Ein Haken heißt:** im Spiel ausgeführt und das Spiel hat reagiert, nicht nur: es gibt eine Taste dafür.

## Bewegungsarten

Die Spalten nennen die Vorlage „Ziehen mit A“. In der Vorlage „Bewegungstaste“ heißt „links halten und ziehen“: Mitte oder Strg halten und schnell
ziehen; Drehen Q und E (oder Rad), Schütteln Umschalt, Stoßen T, aufrecht V, quer X; am Gamepad neigt LT, L3 hält quer.

| Art | Wii-Fernbedienung | Maus und Tasten | Gamepad | Stand |
|---|---|---|---|---|
| ZEIG | auf den Bildschirm zeigen, A | Maus, links | linker Stick, A | geht |
| GREIF | zeigen, dann A | Maus, links | linker Stick, A | geht |
| TASTE2 | Taste 2 | 2 oder Daumentaste | RB | geht |
| STEUERKREUZ | Steuerkreuz, Tasten 1 und 2 | I J K L, 1, 2 | Steuerkreuz, Y, RB | Maus/Tasten geht (Flöte), Gamepad offen |
| SCHÜTTEL | kräftig schütteln | E halten | B halten | geht |
| ZIEH | aufrecht halten, nach unten ziehen | links halten, Maus nach unten | rechter Stick nach unten | geht |
| SÄGE | vor und zurück | links halten, Maus hoch und runter | rechter Stick hoch und runter | geht (1/2 Baum, Maus und Gamepad) |
| STOSS | nach vorn stoßen | links halten, Maus nach oben (oder F) | rechter Stick nach oben | geht mit der Maus (Schlüssel), Gamepad offen |
| DREH | um die Längsachse drehen | Mausrad, endlos | L3 halten, linker Stick seitlich | geht mit der Maus, Gamepad offen |
| DREHEN+A | drehen, im richtigen Winkel A | Mausrad, links | L3 + linker Stick, A | geht mit der Maus (2/4, 2/5), Gamepad offen |
| SCHLÜSSEL | nach vorn stoßen, dann rechts drehen | links halten, Maus nach oben, dann Rad | rechter Stick nach oben, dann L3 + linker Stick | geht mit der Maus (2/0, 2/2, 3/0), Gamepad offen |
| UMDREH | aufrecht halten und nach oben rucken | Q halten, links halten und Maus nach oben | LB halten, rechter Stick nach oben | geht mit der Maus (2/5, 3/0), Gamepad offen |
| KIPP | drehen, bis es herausfällt, oder werfen | Mausrad, 11 bis 12 Rasten | L3 + linker Stick | geht mit der Maus (2/1), Gamepad offen |
| HEB | mit Kraft nach oben | E halten oder links halten, Maus nach oben | B oder rechter Stick nach oben | geht mit der Maus (2/1), Gamepad offen |
| SEITLICH | aufrecht, nach links und rechts schwingen | links halten, Maus seitlich | rechter Stick seitlich | gemessen, im Spiel offen |
| BOGEN | im großen Bogen nach links oder rechts | links halten, Maus seitlich | rechter Stick seitlich | geht mit der Maus (2/4, 3/0), Gamepad offen |
| WISCH | zeigen und schütteln | Maus, E | linker Stick, B | gemessen, im Spiel offen |
| SCHAUFEL | nach vorn stechen, zur Seite werfen | F, dann A oder D (oder links halten und ziehen) | rechter Stick nach oben, dann seitlich | gemessen, im Spiel offen |
| SCHLAG | im richtigen Moment schwingen | links halten, Maus seitlich | rechter Stick | gemessen, im Spiel offen |
| WEDEL | hoch und runter wedeln | links halten, Maus hoch/runter | rechter Stick | gemessen, im Spiel offen |
| ZIEHZURÜCK | zu sich ziehen | links halten, Maus nach unten | rechter Stick nach unten | gemessen, im Spiel offen |
| FLASCHE | gerade hoch und runter | links halten, Maus hoch/runter | rechter Stick | gemessen, im Spiel offen |
| ANGEL | auswerfen, beim Biss anschlagen, einholen | E kurz zum Auswerfen, E halten, solange LOS! dasteht | B ebenso | geht mit der Maus (2/2), Gamepad offen |
| SCHWERT | aufrecht oder quer halten und schlagen | Q oder X halten, dazu ziehen | LB oder LT, dazu rechter Stick | gemessen, im Spiel offen |
| PARADE | quer gegen Hieb von oben, aufrecht gegen Hieb von der Seite | X oder Q halten | LT oder LB halten | gemessen, im Spiel offen |
| QUERWURF | an beiden Enden quer halten, nach oben rucken | X halten, dazu E oder links halten und Maus nach oben | LT halten, dazu B | geht mit der Maus (2/2, 2/5), Gamepad offen |
| QUERSTOSS | quer halten, nach vorn stoßen | X und links halten, Maus nach oben (oder F, nur gerade nach vorn) | LT halten, rechter Stick nach oben | gemessen, im Spiel offen |
| PUMP | quer halten, hoch und runter | X halten, links halten, Maus hoch/runter | LT halten, rechter Stick hoch/runter | geht (5/0, Maus und Gamepad) |
| BALANCE | quer halten, ausbalancieren | X halten, Mausrad (oder X und Strg halten, Maus seitlich) | LT und L3 halten, linker Stick seitlich | gemessen, im Spiel offen |
| KURBEL | quer halten, im Kreis drehen | Mausrad oder X halten und Maus kreisen | LT halten, linker Stick kreisen | geht mit der Maus (2/1), Gamepad offen |
| WIRBEL | aufrecht, kreisen, dann zeigen | Q halten, Maus kreisen | LB halten, linker Stick kreisen | gemessen, im Spiel offen |
| GIESS | aufrecht halten, nach links neigen | Q halten, Maus nach links | LB halten, linker Stick nach links | gemessen, im Spiel offen |
| NEIG | hoch/runter und links/rechts neigen | Strg halten, Maus bewegen | L3 halten, linker Stick | Steuerung geht (Geschütz 7/0, Maus und Gamepad); Linse in 3/0 nur mit Testbefehlen gelöst |
| ZIEL | aufrecht, drehen und neigen, A feuert | Q und Strg halten, Maus bewegen, links feuert | LB und L3 halten, linker Stick, A feuert | geht (7/0, Maus und Gamepad) |
| OHR | ans Ohr halten | Strg halten, Maus nach unten und so bleiben; umdrehen legt auf | L3 halten, linker Stick nach unten | geht (6/2, Maus und Gamepad) |

## Gemessen: Maus und Gamepad geben dem Spiel dieselben Werte (27.12.2026)

Echte Mausereignisse und Test-Gamepad in 3/0, gelesen aus dem Spielspeicher (Beschleunigung in g). Das zeigt, dass beide Wege
gleich ankommen, nicht, dass jede einzelne Stelle im Spiel damit lösbar ist. Für M5 genügt das auf Entscheidung des Nutzers.

| Eingabe | Maus | Gamepad |
|---|---|---|
| quer halten | ax −0,94 | ax −0,94 |
| aufrecht halten | az 0,94 | az 0,94 |
| schütteln | ay −3,3 bis 3,3 | ay −3,3 bis 3,3 |
| stoßen, zurückziehen | ay und az −3,3 bis 3,3 | gleich |
| seitlich schwingen | ax −3,3 bis 3,3 | gleich |
| aufrecht, nach oben rucken | ay und az −3,3 bis 3,3 | gleich |
| quer, kurbeln | ax und ay −0,95 bis 0,90 | gleich |
| aufrecht, seitlich neigen | ax bis 0,93 | ax bis 0,94 |
| quer, balancieren (Strg / L3) | az −0,74 bis 0,72 | az −0,78 bis 0,70 |
| aufrecht, kreisen | ax ±0,32, ay −0,95 bis 0,32 (kleiner Kreis; wächst mit dem Kreis) | ax ±0,85, ay −0,95 bis 0,88 (halber Ausschlag) |
| neigen von Hand | ax bis −0,74, az bis 0,52 (soweit bewegt) | ax bis −0,55, az bis 0,54 (nach 1 s) |
| quer, ziehen nach oben / rechter Stick nach oben | ax und ay ±3,3 | gleich |

## Je Stufe

Haken nur, wo der Beleg für genau dieses Objekt vorliegt. Gebiet 2 und 3/0 sind mit der Maus zu Ende gespielt, die
Objekte dort aber nicht einzeln abgehakt; belegt sind die Arten in der Tabelle oben.

| Stufe | Film | Objekt | Art | Maus | Pad |
|---|---|---|---|---|---|
| 1/0 Flugzeug | 01_00_10 | Hebel der Luke | ZIEH | ✓ | ✓ |
| 1/1 Freier Fall | 01_00_00 | Schirm öffnen | TASTE2 | ✓ | ✓ |
| 1/2 Dschungel | 01_00_01 | Tausendfüßler-Säge | SÄGE | ✓ | ✓ |
| 1/2 Dschungel | 01_00_11 | am Ast hängen | SCHÜTTEL | ✓ | ✓ |
| 1/2 Dschungel | 01_02_12 | Baum schütteln | SCHÜTTEL | ✓ | ✓ |
| 2/0 | 02_00_00_0 | Schlangenzange: greifen | GREIF |  |  |
| 2/0 | 02_00_00_1 | Schlangenzange: ziehen | ZIEH |  |  |
| 2/0 | 02_00_01 | Schlüssel | SCHLÜSSEL |  |  |
| 2/0 | 02_00_10 | Palme | SCHÜTTEL |  |  |
| 2/1 | 02_01_00_0 | Zange: greifen | GREIF |  |  |
| 2/1 | 02_01_00_1 | Zange: Knochen heben | HEB |  |  |
| 2/1 | 02_01_01 | Pilz in den Topf | KIPP |  |  |
| 2/1 | 02_01_02 | Kokosnuss ins Loch | KIPP |  |  |
| 2/1 | 02_01_03 | Gong schlagen | SCHÜTTEL |  |  |
| 2/1 | 02_01_04 | Flöte | STEUERKREUZ |  |  |
| 2/1 | 02_01_10 | Palme | SCHÜTTEL |  |  |
| 2/1 | 02_01_11 | schwerer Fels | HEB |  |  |
| 2/1 | 02_01_12 | Gondel kurbeln | KURBEL |  |  |
| 2/2 | 02_02_00 | Bombe hochwerfen | QUERWURF |  |  |
| 2/2 | 02_02_01_0 | Wurm werfen | SCHÜTTEL |  |  |
| 2/2 | 02_02_01_1 | Wurm auf den Haken | ZIEH |  |  |
| 2/2 | 02_02_02 | Schlüssel | SCHLÜSSEL |  |  |
| 2/2 | 02_02_03 | Stöpsel | QUERWURF |  |  |
| 2/2 | 02_02_10 | Angel | ANGEL |  |  |
| 2/4 | 02_04_00_0 | Kurbelgriff umdrehen | UMDREH |  |  |
| 2/4 | 02_04_00_1 | Arm der Statue | BOGEN |  |  |
| 2/4 | 02_04_10 | Säulenstück | DREHEN+A |  |  |
| 2/4 | 02_04_11 | Hebel | ZIEH |  |  |
| 2/5 | 02_05_00 | Säge | SÄGE |  |  |
| 2/5 | 02_05_01 | Stock anzünden | ZEIG |  |  |
| 2/5 | 02_05_02 | Vase auf die Säule | QUERWURF |  |  |
| 2/5 | 02_05_03_0 | Schirm umdrehen | UMDREH |  |  |
| 2/5 | 02_05_03_1 | Schirm öffnen | TASTE2 |  |  |
| 2/5 | 02_05_10 | Steinteil einpassen | DREHEN+A |  |  |
| 3/0 | 03_00_00_0 | Eisstab umdrehen | UMDREH |  |  |
| 3/0 | 03_00_00_1 | Eisspiegel ausrichten | NEIG |  |  |
| 3/0 | 03_00_00_2 | Schlüssel | SCHLÜSSEL |  |  |
| 3/0 | 03_00_10 | Hebel | BOGEN |  |  |
| 3/0 | 03_00_11 | Schiebefeld | ZEIG |  |  |
| 3/1 | 03_01_00 | Schirm öffnen | TASTE2 |  |  |
| 3/1 | 03_01_01 | Schaufel | SCHAUFEL |  |  |
| 3/1 | 03_01_02 | Rohr in den Schnee | STOSS |  |  |
| 3/1 | 03_01_10 | Baum | SCHÜTTEL |  |  |
| 3/2 | 03_02_00 | Hammer | SCHÜTTEL |  |  |
| 3/2 | 03_02_01_0 | Bohrer auf Eis | KURBEL |  |  |
| 3/2 | 03_02_01_1 | Bohrer am Zahnrad | KURBEL |  |  |
| 3/2 | 03_02_02 | Stachel | STOSS |  |  |
| 3/2 | 03_02_03 | Säge | SÄGE |  |  |
| 3/2 | 03_02_04 | Zange | GREIF |  |  |
| 3/2 | 03_02_05 | Totem | QUERWURF |  |  |
| 3/2 | 03_02_06 | Kugel stoßen | QUERSTOSS |  |  |
| 3/2 | 03_02_10 | Kung-Fu-Stoß | QUERSTOSS |  |  |
| 3/2 | 03_02_11 | schwerer Block | HEB |  |  |
| 3/5 | 03_05_00 | Eisstück einpassen | DREHEN+A |  |  |
| 3/5 | 03_05_10 | Eisreflektor | DREH |  |  |
| 3/5 | 03_05_11 | Hebel | ZIEH |  |  |
| 4/0 | 04_00_00 | Becher: Wasser holen, gießen | GIESS |  |  |
| 4/0 | 04_00_01 | Gefäß unter Wasser füllen | GIESS |  |  |
| 4/0 | 04_00_10 | Lichterfolge | STEUERKREUZ |  |  |
| 4/0 | 04_00_11 | Hebel | ZIEH |  |  |
| 4/1 | 04_01_00 | Säge | SÄGE |  |  |
| 4/1 | 04_01_10 | schwerer Fels | HEB |  |  |
| 4/2 | 04_02_00 | Zange: nach hinten greifen | ZEIG |  |  |
| 4/2 | 04_02_10 | Roboter lenken | STEUERKREUZ |  |  |
| 4/2 | 04_02_11 | Teil einpassen | DREHEN+A |  |  |
| 4/2 | 04_02_12 | Hebel | ZIEH |  |  |
| 4/2 | 04_02_13 | Drehschloss | DREH |  |  |
| 4/3 | 04_03_00 | Schläger | SCHLAG |  |  |
| 4/3 | 04_03_01_0 | Totem anschieben | QUERSTOSS |  |  |
| 4/3 | 04_03_01_1 | Totem ins Loch | QUERSTOSS |  |  |
| 4/3 | 04_03_02 | Nagel herausdrehen | DREH |  |  |
| 4/3 | 04_03_10 | Hebel | ZIEH |  |  |
| 4/3 | 04_03_11 | Statue drehen | DREH |  |  |
| 4/5 | 04_05_00_0 | Drache streicheln | SCHÜTTEL |  |  |
| 4/5 | 04_05_00_1 | Drache am Schwanz ziehen | ZIEHZURÜCK |  |  |
| 4/5 | 04_05_00_2 | Drache umarmen | SEITLICH |  |  |
| 4/5 | 04_05_10 | Hebel hoch/runter | ZIEH |  |  |
| 5/0 | 05_00_10 | Kanone | ZIEL |  |  |
| 5/0 | 05_00_11 | Hebelgriff quer | PUMP | ✓ | ✓ |
| 5/0 | 05_00_12 | Luke wegschieben | HEB |  |  |
| 5/0 | 05_00_13 | Zündschlüssel | DREH |  |  |
| 5/0 | 05_00_14 | Steuerhebel | ZIEHZURÜCK |  |  |
| 6/0 | 06_00_00 | Schlüssel | SCHLÜSSEL |  |  |
| 6/0 | 06_00_10 | Zahnrad umschalten | DREH |  |  |
| 6/0 | 06_00_11 | Glocke | SCHÜTTEL |  |  |
| 6/0 | 06_00_12 | Ziehgriff | ZIEH |  |  |
| 6/1 | 06_01_00_0 | Besen: Wolken wegwischen | WISCH |  |  |
| 6/1 | 06_01_00_1 | Besen in Farbe tunken | ZEIG |  |  |
| 6/1 | 06_01_00_2 | Besen umdrehen | UMDREH |  |  |
| 6/1 | 06_01_00_3 | Besen: ansetzen und malen | STOSS |  |  |
| 6/1 | 06_01_01 | Pinsel | ZEIG |  |  |
| 6/1 | 06_01_02_0 | Wasserhahn einsetzen | STOSS |  |  |
| 6/1 | 06_01_02_1 | Wasserhahn aufdrehen | DREH |  |  |
| 6/1 | 06_01_03 | Schlüssel | SCHLÜSSEL |  |  |
| 6/1 | 06_01_10 | ins Bild greifen | STOSS |  |  |
| 6/1 | 06_01_11 | Kordel | ZIEH |  |  |
| 6/2 | 06_02_00 | Schlüssel | SCHLÜSSEL |  |  |
| 6/2 | 06_02_01 | Kurbel | KURBEL |  |  |
| 6/2 | 06_02_10 | Vorhang | SEITLICH |  |  |
| 6/2 | 06_02_11 | Hörer abnehmen | HEB |  |  |
| 6/2 | 06_02_12 | Hörer ans Ohr | OHR | ✓ | ✓ |
| 6/3 | 06_03_00 | Flasche 1 gießen | GIESS |  |  |
| 6/3 | 06_03_01_0 | Flasche 2 öffnen | FLASCHE |  |  |
| 6/3 | 06_03_01_1 | Flasche 2 gießen | GIESS |  |  |
| 6/3 | 06_03_02_0 | Flasche 3 öffnen | FLASCHE |  |  |
| 6/3 | 06_03_02_1 | Flasche 3 gießen | GIESS |  |  |
| 6/3 | 06_03_03_0 | Flasche 4 öffnen | FLASCHE |  |  |
| 6/3 | 06_03_03_1 | Flasche 4 gießen | GIESS |  |  |
| 6/3 | 06_03_04 | Becherglas gießen | GIESS |  |  |
| 6/3 | 06_03_05_0 | Schlüssel fallen lassen | KIPP |  |  |
| 6/3 | 06_03_05_1 | Schlüssel | SCHLÜSSEL |  |  |
| 6/3 | 06_03_06 | Säge | SÄGE |  |  |
| 6/3 | 06_03_07_0 | Zange: greifen | GREIF |  |  |
| 6/3 | 06_03_07_1 | Zange: ziehen | ZIEH |  |  |
| 6/3 | 06_03_08 | Hammer am Rohr | SCHÜTTEL |  |  |
| 6/3 | 06_03_10 | Pumpe | PUMP |  |  |
| 6/3 | 06_03_11 | Baum | SCHÜTTEL |  |  |
| 6/3 | 06_03_12 | Kette | ZIEH |  |  |
| 6/5 | 06_05_00_0 | Zange: greifen | GREIF |  |  |
| 6/5 | 06_05_00_1 | Zange: ziehen | ZIEH |  |  |
| 6/5 | 06_05_01_0 | Schirm umdrehen | UMDREH |  |  |
| 6/5 | 06_05_01_1 | Schirm: einhaken, ziehen | ZIEH |  |  |
| 6/5 | 06_05_01_2 | Schirm öffnen | TASTE2 |  |  |
| 7/0 | 07_00_00 | Köder werfen | SCHÜTTEL |  |  |
| 7/0 | 07_00_10 | Kanone | ZIEL | ✓ | ✓ |
| 7/0 | 07_00_11 | Angel | ANGEL |  |  |
| 7/0 | 07_00_12 | Hebel im Schiff | ZIEH |  |  |
| 7/0 | 07_00_13 | Hebel an Deck | ZIEH |  |  |
| 8/0 | 08_00_00 | Glocke | SCHÜTTEL |  |  |
| 8/0 | 08_00_01 | Vase füllen und kippen | GIESS |  |  |
| 8/0 | 08_00_02_0 | Schwert herausziehen | SEITLICH |  |  |
| 8/0 | 08_00_02_1 | Schwert 1: schlagen | SCHWERT |  |  |
| 8/0 | 08_00_02_2 | Schwert 1: abwehren | PARADE |  |  |
| 8/0 | 08_00_03_0 | Schwert 2: schlagen | SCHWERT |  |  |
| 8/0 | 08_00_03_1 | Schwert 2: abwehren | PARADE |  |  |
| 8/0 | 08_00_04_0 | Stange schlagen | SEITLICH |  |  |
| 8/0 | 08_00_04_1 | Seiltanz | BALANCE |  |  |
| 8/0 | 08_00_05 | Stein werfen | QUERWURF |  |  |
| 8/0 | 08_00_06 | Feuerzeug | STEUERKREUZ |  |  |
| 8/0 | 08_00_07_0 | Zange: greifen | GREIF |  |  |
| 8/0 | 08_00_07_1 | Zange: ziehen | ZIEH |  |  |
| 8/0 | 08_00_10 | Schild | PARADE |  |  |
| 8/0 | 08_00_11 | Kette | ZIEH |  |  |
| 8/0 | 08_00_12 | Totenkopf ausschütteln | UMDREH |  |  |
| 8/0 | 08_00_13 | Fächer | WEDEL |  |  |
| 8/0 | 08_00_14 | Seil im richtigen Moment | ZIEHZURÜCK |  |  |
| 8/0 | 08_00_15 | Hebel am Boden | ZIEH |  |  |
| 8/0 | 08_00_16 | Schieber | ZIEH |  |  |
| 8/0 | 08_00_17 | schwerer Fels | HEB |  |  |
| 8/1 | 08_01_10 | Glocke | SCHÜTTEL |  |  |
| 8/1 | 08_01_11 | Kanone | ZIEL |  |  |
| 8/1 | 08_01_12 | Anker schleudern | WIRBEL |  |  |
| 8/1 | 08_01_13 | Anker einholen | KURBEL |  |  |
| 8/1 | 08_01_14 | Roboterarm | ZEIG |  |  |
| 8/1 | 08_01_15 | wegwerfen | SCHÜTTEL |  |  |
| 8/1 | 08_01_16 | Hut herunterschlagen | SCHÜTTEL |  |  |

Ohne eigenen Film: Wiki bimmeln (überall) | R | X, in 1/2 mit beidem geprüft.

## Haltungen, die das Spiel anzeigt

Hat Zack etwas in der Hand, steht die Nummer der Haltung in `8054A084` (ein Byte, 0 bis 25), `8054A07C` ist dann nicht null.
`8054BDD0` ist nicht null, solange das große Bild offen ist (beim ersten Greifen und mit Minus). Alle 26 im laufenden Spiel gesehen.

| Nummern | Haltung | Unsere Bilder zeigen |
|---|---|---|
| 0–4 | zeigt nach vorn (1 mit HALT!) | Zeigen, A, Drehen |
| 6, 7, 8, 10, 11, 23 | aufrecht (8 mit LOS!) | Schwingen, Schütteln, aufrecht halten |
| 9, 12–15, 19, 21 | Arm ausgestreckt (14 HALT!, 15 LOS!) | Schwingen, Stoßen, Drehen |
| 5, 24 | beide Hände unten | hoch und runter, Schütteln |
| 18, 20, 25 | quer in beiden Händen | quer halten, dazu schwingen, Kurbeln |
| 16, 17 | quer, Steuerkreuz und 1/2 | Steuerkreuz, 1, 2 |
| 22 | am Ohr | neigen und nach unten halten |
