#!/usr/bin/env python3
"""Sammelt die Shader-Beschreibungen aus Testläufen zu einer Startliste, die das Programm vor dem Spiel baut.

make_shader_seed.py ZIEL.db [--ohne ALTE.db] QUELLE.db [QUELLE.db ...]     (aus MadWorldRecomp)
Ins Repo gehoert die gepackte Fassung, das Programm bekommt sie beim Bauen:
  Z=work/initial_pipeline_cache.db; python3 tools/make_shader_seed.py $Z work/test_*/WiiCompiled/Cache/pipeline_cache.db
  tar --sort=name --mtime=@0 --owner=0 --group=0 -cJf engine/wiicompiled/runtime/assets/pipeline/rtzp08_pipeline_cache.tar.xz -C work initial_pipeline_cache.db
Quellen: <Datenordner>/WiiCompiled/Cache/pipeline_cache.db. --ohne lässt unveränderte Zeilen einer alten Liste weg
(die mitgelieferte stammt von Mario Kart Wii). Enthält nur Grafikzustände (GX), keine Texturen und keinen Spielcode."""
import os, sqlite3, sys

SPALTEN = "type, hash, config_version, config_size, config, first_frame_used"


def lese(pfad):
    # normal öffnen, damit auch Zeilen aus dem -wal dabei sind; geschrieben wird nichts
    c = sqlite3.connect(f"file:{pfad}?mode=ro", uri=True)
    try: return {(z[0], z[1]): z for z in c.execute(f"SELECT {SPALTEN} FROM pipeline_cache")}
    finally: c.close()


def sammle(quellen, alt=None):
    alles = {}
    for q in quellen:
        for k, z in q.items():
            if alt and k in alt and z[5] == alt[k][5]: continue   # nie selbst benutzt, nur mitgeliefert
            if k not in alles or z[2] > alles[k][2] or z[2] == alles[k][2] and z[5] < alles[k][5]: alles[k] = z
    if not alles: return []
    neu = {t: max(z[2] for z in alles.values() if z[0] == t) for t in {k[0] for k in alles}}
    return sorted((z for z in alles.values() if z[2] == neu[z[0]]), key=lambda z: (z[5], z[0], z[1]))


def schreibe(ziel, zeilen):
    if os.path.exists(ziel): os.remove(ziel)
    c = sqlite3.connect(ziel)
    c.executescript("""CREATE TABLE aurora_schema(value INTEGER); INSERT INTO aurora_schema VALUES (1);
        CREATE TABLE pipeline_cache (type INTEGER NOT NULL, hash INTEGER NOT NULL, config_version INTEGER NOT NULL,
          config_size INTEGER NOT NULL, config BLOB NOT NULL, first_frame_used INTEGER NOT NULL, PRIMARY KEY (type, hash));
        CREATE INDEX pipeline_cache_load_order_idx ON pipeline_cache(type, config_version, first_frame_used);""")
    c.executemany(f"INSERT INTO pipeline_cache ({SPALTEN}) VALUES (?,?,?,?,?,?)", zeilen)
    c.commit(); c.execute("VACUUM"); c.close()


if __name__ == "__main__":
    a = sys.argv[1:]; alt = None
    if "--ohne" in a: i = a.index("--ohne"); alt = lese(a[i + 1]); del a[i:i + 2]
    if len(a) < 2: sys.exit(__doc__)
    q = [lese(p) for p in a[1:]]
    for p, x in zip(a[1:], q): print(f"{len(x):6d}  {p}")
    z = sammle(q, alt); schreibe(a[0], z)
    print(f"{len(z):6d}  -> {a[0]} ({os.path.getsize(a[0]) >> 10} kB), je Art: { {t: sum(x[0] == t for x in z) for t in sorted({x[0] for x in z})} }")
