# Laeuft in gdb: zeichnet auf, welche uebersetzten Spielfunktionen (func_XXXXXXXX) in SEK Sekunden mindestens einmal laufen.
# gdb -p PID -batch -ex "python SEK=3; AUS='datei'" -x tools/coverage.py
import re, threading, os, signal, subprocess, bisect
gdb.execute("set pagination off"); gdb.execute("set confirm off"); gdb.execute("set breakpoint pending off")
out = subprocess.run(["nm", gdb.current_progspace().filename], capture_output=True, text=True).stdout
addr = {n: int(a, 16) for a, n in re.findall(r"^(\w+) [tT] \w*?(func_80[0-9A-F]{6})\w*$", out, re.M) if VON <= int(n[5:], 16) < BIS}
names = {a: n for n, a in addr.items()}
seen = {}


class B(gdb.Breakpoint):
    def stop(self):
        # Ruecksprungadresse liegt beim Eintritt oben auf dem Stapel
        back = int(gdb.parse_and_eval("*(unsigned long*)$rsp"))
        seen[self.guest] = back
        self.enabled = False
        return False


for a, n in names.items(): B(f"*{a:#x}", internal=True).guest = n
PID = gdb.selected_inferior().pid  # im Zeitgeber waere die Abfrage ungueltig (0 traefe die eigene Prozessgruppe)
assert PID > 1
threading.Timer(SEK, os.kill, (PID, signal.SIGINT)).start()
gdb.execute("continue")
allnames = {int(a, 16): n for a, n in re.findall(r"^(\w+) [tTwW] (\w+)$", out, re.M)}
order = sorted(allnames)
with open(AUS, "w") as f:
    for n in sorted(seen): 
        i = bisect.bisect_right(order, seen[n]) - 1
        f.write(f"{n[5:]} von {allnames[order[i]]}\n")
print(len(names), "beobachtet,", len(seen), "gelaufen")
gdb.execute("kill")
