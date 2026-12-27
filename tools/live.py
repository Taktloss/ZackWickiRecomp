#!/usr/bin/env python3
"""Steuert einen laufenden eigenen Testlauf von Hand fern und macht Bilder.

Lauf starten (bleibt offen):  WIICOMPILED_INPUT_LIVE=$PWD/work/test_x/live TESTORDNER=work/test_x tools/run_game.sh foto 3000 &
live.py ORDNER BEFEHL ...     der Reihe nach:
  A  B  PLUS …     kurz druecken        +B / -B      halten / loslassen
  POS=x,y          Zeiger setzen (-1..1, y nach unten)
  ZU=x,y/SEK       Zeiger dorthin gleiten lassen
  TILT=GRAD        Fernbedienung drehen
  0.5              warten               FOTO=NAME    Bild nach ORDNER/NAME.png
"""
import os, re, subprocess, sys, time


def environment(folder):
    pid = int(open(folder + "/pid").read())
    assert os.readlink(f"/proc/{pid}/exe").startswith(os.getcwd() + "/"), "fremder Prozess"
    return dict(e.split("=", 1) for e in open(f"/proc/{pid}/environ").read().split("\0") if "=" in e)


class Live:
    def __init__(self, folder):
        self.folder, self.env = folder, environment(folder)
        self.path, self.held, self.pos, self.tilt = self.env["WIICOMPILED_INPUT_LIVE"], set(), None, None
        if os.path.exists(self.path):  # weitermachen, wo der letzte Aufruf aufgehoert hat
            for word in open(self.path).read().split():
                if word.startswith("POS="): self.pos = tuple(map(float, word[4:].split(",")))
                elif word.startswith("TILT="): self.tilt = float(word[5:])
                else: self.held.add(word)

    def write(self, extra=()):
        words = [*self.held, *extra]
        if self.pos: words.append("POS=%.4f,%.4f" % self.pos)
        if self.tilt is not None: words.append("TILT=%g" % self.tilt)
        with open(self.path + ".neu", "w") as f: f.write(" ".join(words))
        os.replace(self.path + ".neu", self.path)

    def do(self, word):
        if re.fullmatch(r"[\d.]+", word) and word not in "12": time.sleep(float(word))
        elif word[0] == "+": self.held.add(word[1:]); self.write()
        elif word[0] == "-": self.held.discard(word[1:]); self.write()
        elif word.startswith("POS="): self.pos = tuple(map(float, word[4:].split(","))); self.write()
        elif word.startswith("TILT="): self.tilt = float(word[5:]); self.write()
        elif word.startswith("ZU="):
            goal, _, seconds = word[3:].partition("/")
            goal, start, n = tuple(map(float, goal.split(","))), self.pos or (0, 0), max(1, int(float(seconds or 0.5) * 60))
            for i in range(1, n + 1):
                self.pos = tuple(a + (b - a) * i / n for a, b in zip(start, goal)); self.write(); time.sleep(1 / 60)
        elif word.startswith("FOTO="):
            target = os.path.abspath(f"{self.folder}/{word[5:]}.png")
            if os.path.exists(target): os.remove(target)
            subprocess.run(["gamescopectl", "screenshot", target], env={**os.environ, **self.env, "LD_PRELOAD": ""}, capture_output=True)
            for _ in range(50):
                if os.path.exists(target) and os.path.getsize(target): break
                time.sleep(0.05)
            else: print("kein Bild:", target)
        else: self.write([word]); time.sleep(0.12); self.write(); time.sleep(0.05)


if __name__ == "__main__":
    live = Live(sys.argv[1])
    for word in sys.argv[2:]: live.do(word)
