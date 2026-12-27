#!/usr/bin/env python3
"""Steuert einen laufenden eigenen Testlauf von Hand fern und macht Bilder.

Lauf starten (bleibt offen):  WIICOMPILED_INPUT_LIVE=$PWD/work/test_x/live TESTORDNER=work/test_x tools/run_game.sh foto 3000 &
live.py ORDNER BEFEHL ...     der Reihe nach:
  A  B  PLUS …     kurz druecken        +B / -B      halten / loslassen
  POS=x,y          Zeiger setzen (-1..1, y nach unten)
  ZU=x,y/SEK       Zeiger dorthin gleiten lassen
  TILT=GRAD        Fernbedienung drehen
  PITCH=GRAD       nach oben kippen (90 = zeigt zur Decke)
  ROOM=0301        in diese Stufe springen, ROOM=FFFF beendet die laufende (wie eine geoeffnete Truhe)
  +FREI            Zeiger aus WIICOMPILED_INPUT_SCRIPT loslassen (Maus und Stick zeigen wieder)
  0.5              warten               FOTO=NAME    Bild nach ORDNER/NAME.png
Test-Gamepad (Lauf mit WIICOMPILED_TEST_PAD=1 starten), echter Weg ueber SDL:
  P:south          Taste kurz druecken  +P:lb / -P:lb  halten   PL=x,y / PR=x,y  Stick stellen (0,0 = loslassen)
  Tasten: south east west north back start guide lb rb l3 r3 up down left right left_trigger right_trigger
Echte Mausereignisse, nur auf dem eigenen Bildschirm des Testlaufs (ohne WIICOMPILED_INPUT_LIVE nutzbar):
  M=x,y            Maus dorthin         MZU=x,y/SEK  dorthin ziehen
  KREIS=n/SEK      n Kreise in SEK Sekunden um die jetzige Stelle (- = links herum)
  T:x              echte Taste druecken, +T:x / -T:x halten / loslassen (Namen von xdotool)
  ML  MR           links / rechts klicken   +MR / -MR   halten / loslassen   RAD=N  N Rasten am Rad (- = zurueck)
"""
import math, os, re, subprocess, sys, time


def environment(folder):
    if os.path.exists(folder + "/umgebung"):  # tools/dolphin_lauf.sh: im Flatpak ist /proc/PID/environ nicht lesbar
        return dict(e.split("=", 1) for e in open(folder + "/umgebung").read().split("\0") if "=" in e)
    pid = int(open(folder + "/pid").read())
    assert os.readlink(f"/proc/{pid}/exe").startswith(os.getcwd() + "/"), "fremder Prozess"
    return dict(e.split("=", 1) for e in open(f"/proc/{pid}/environ").read().split("\0") if "=" in e)


class Live:
    def __init__(self, folder):
        self.folder, self.env = folder, environment(folder)
        self.path, self.held, self.pos, self.tilt = self.env.get("WIICOMPILED_INPUT_LIVE", folder + "/live"), set(), None, None
        self.pitch = None
        self.mouse, self.size = (0.0, 0.0), None
        if os.path.exists(self.path):  # weitermachen, wo der letzte Aufruf aufgehoert hat
            for word in open(self.path).read().split():
                if word.startswith("POS="): self.pos = tuple(map(float, word[4:].split(",")))
                elif word.startswith("PITCH="): self.pitch = float(word[6:])
                elif word.startswith("TILT="): self.tilt = float(word[5:])
                else: self.held.add(word)

    def write(self, extra=()):
        words = [*self.held, *extra]
        if self.pos: words.append("POS=%.4f,%.4f" % self.pos)
        if self.tilt is not None: words.append("TILT=%g" % self.tilt)
        if self.pitch is not None: words.append("PITCH=%g" % self.pitch)
        with open(self.path + ".neu", "w") as f: f.write(" ".join(words))
        os.replace(self.path + ".neu", self.path)

    def xdo(self, *args):
        own = os.environ.get("DISPLAY")
        assert self.env["DISPLAY"] != own, "das waere der Bildschirm des Nutzers"
        subprocess.run(["xdotool", *map(str, args)], env={"PATH": os.environ["PATH"], "DISPLAY": self.env["DISPLAY"],
                       "XAUTHORITY": self.env.get("XAUTHORITY", "")}, check=True)

    def move(self, x, y):
        if self.size is None:
            env = {"PATH": os.environ["PATH"], "DISPLAY": self.env["DISPLAY"], "XAUTHORITY": self.env.get("XAUTHORITY", "")}
            get = lambda *a: subprocess.run(["xdotool", *a], env=env, capture_output=True, text=True, check=True).stdout
            self.window = get("search", "--onlyvisible", "--name", self.env.get("FENSTER", "^WiiCompiled$")).split()[0]
            self.size = tuple(map(int, re.search(r"Geometry: (\d+)x(\d+)", get("getwindowgeometry", self.window)).groups()))
            # In gamescope traegt xdotool sonst die Fensterlage in die Koordinaten hinein (mit Xvfb geprueft: SDL rechnet richtig)
            self.xdo("windowmove", self.window, 0, 0); time.sleep(0.2)
        self.mouse = (x, y)
        self.xdo("mousemove", "--window", self.window, round(self.size[0] * (1 + x) / 2), round(self.size[1] * (1 + y) / 2))

    def do(self, word):
        if word == "+FREI": self.pos = None
        button = {"ML": 1, "MR": 3}.get(word.lstrip("+-"))
        if button: self.xdo({"+": "mousedown", "-": "mouseup"}.get(word[0], "click"), *(["--delay", 100] if word[0] == "M" else []), button)
        elif word.startswith("M="): self.move(*map(float, word[2:].split(",")))
        elif word.startswith("RAD="): self.xdo("click", "--repeat", abs(int(word[4:])), "--delay", 40, 4 if int(word[4:]) > 0 else 5)
        elif word.startswith("MZU="):
            goal, _, seconds = word[4:].partition("/")
            goal, start, n = tuple(map(float, goal.split(","))), self.mouse, max(1, int(float(seconds or 0.5) * 30))
            for i in range(1, n + 1): self.move(*(a + (b - a) * i / n for a, b in zip(start, goal))); time.sleep(1 / 30)
        elif re.fullmatch(r"[+-]?T:\w+", word):
            if self.size is None: self.move(*self.mouse)
            self.xdo({"+": "keydown", "-": "keyup"}.get(word[0], "key"), *(["--delay", 100] if word[0] == "T" else []), word.split(":")[1])
        elif word.startswith("KREIS="):
            turns, _, seconds = word[6:].partition("/")
            (x, y), n = self.mouse, max(1, int(float(seconds or 2) * 30))
            for i in range(n + 1):
                angle = 2 * math.pi * float(turns) * i / n
                self.move(x + 0.17 * math.cos(angle) - 0.17, y + 0.3 * math.sin(angle)); time.sleep(1 / 30)
            self.move(x, y)
        elif re.fullmatch(r"[\d.]+", word): time.sleep(float(word))
        elif word[0] == "+": self.held.add(word[1:]); self.write()
        elif word[0] == "-": self.held.discard(word[1:]); self.write()
        elif word.startswith("POS="): self.pos = tuple(map(float, word[4:].split(","))); self.write()
        elif word.startswith(("PL=", "PR=")):
            self.held = {w for w in self.held if not w.startswith(word[:3])} | ({word} if word[3:] != "0,0" else set()); self.write()
        elif word.startswith("PITCH="): self.pitch = float(word[6:]); self.write()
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
