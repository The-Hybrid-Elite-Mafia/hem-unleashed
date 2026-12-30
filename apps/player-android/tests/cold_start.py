# HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
"""How long from the tap on the icon until the app's picture is on the glass.   cold_start.py <package> <picture to save>"""
import struct, subprocess, sys, time

package, picture = sys.argv[1:]

def adb(*a):
    return subprocess.run(["adb", *a], capture_output=True, timeout=60).stdout

def lit():
    """Rows of the left rail with its cyan light in them. Nothing else on the phone has a light there."""
    b = adb("exec-out", "screencap")
    w, h = struct.unpack("<II", b[:8])
    head = len(b) - w * h * 4
    rows = range(h * 38 // 100, h * 52 // 100, 8)
    def cyan(y):
        line = b[head + y * w * 4:head + (y * w + w // 10) * 4]
        return any(min(line[x + 1], line[x + 2]) > line[x] + 40 for x in range(0, len(line), 4))
    return sum(map(cyan, rows)) / len(rows)

for i in range(3):
    adb("shell", "am", "force-stop", package)
    adb("shell", "input", "keyevent", "HOME")
    time.sleep(3)
    t = time.monotonic()
    said = adb("shell", "am", "start", "-W", "-n", f"{package}/.MainActivity").decode()
    window = next((l.split()[-1] for l in said.splitlines() if "TotalTime" in l), "?")
    dark = 0.0
    while True:
        asked = time.monotonic()
        if lit() > .8 or asked - t > 40:
            break
        dark = asked - t
    took = f"{dark:.1f} to {asked - t:.1f} s" if asked - t <= 40 else "never in 40 s"
    print(f"MEASURE cold start {i + 1}: window {window} ms, picture on the glass {took} after the start", flush=True)
    if i == 0:
        time.sleep(3)
        open(picture, "wb").write(adb("exec-out", "screencap", "-p"))
