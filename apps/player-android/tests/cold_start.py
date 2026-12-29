# HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
"""How long from the tap on the icon until the app's picture is on the glass.   cold_start.py <package> <picture to save>"""
import struct, subprocess, sys, time

package, picture = sys.argv[1:]

def adb(*a):
    return subprocess.run(["adb", *a], capture_output=True, timeout=60).stdout

def lit():
    """Part of the screen's upper middle (the badge) that is not near black."""
    b = adb("exec-out", "screencap")
    w, h = struct.unpack("<II", b[:8])
    head = len(b) - w * h * 4
    n = got = 0
    for y in range(h * 4 // 100, h * 12 // 100, 6):
        for x in range(w * 42 // 100, w * 58 // 100, 6):
            r, g, bl = b[head + (y * w + x) * 4:][:3]
            n += 1
            got += max(r, g, bl) > 30  # low, as a tip on the first start dims what is behind it
    return got / n

for i in range(3):
    adb("shell", "am", "force-stop", package)
    adb("shell", "input", "keyevent", "HOME")
    time.sleep(3)
    t = time.monotonic()
    said = adb("shell", "am", "start", "-W", "-n", f"{package}/.MainActivity").decode()
    window = next((l.split()[-1] for l in said.splitlines() if "TotalTime" in l), "?")
    while True:
        asked = time.monotonic()
        if lit() > .25 or asked - t > 40:
            break
    took = f"{asked - t:.1f} s" if asked - t <= 40 else "never in 40 s"
    print(f"MEASURE cold start {i + 1}: window {window} ms, picture on the glass at most {took} after the start", flush=True)
    if i == 0:
        time.sleep(3)
        open(picture, "wb").write(adb("exec-out", "screencap", "-p"))
