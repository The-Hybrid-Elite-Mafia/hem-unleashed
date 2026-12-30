# HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
"""Uses the finished kind of build by hand, the way a person would: finds words on the screen and taps them.   tour.py <package> <folder for pictures>"""
import re, subprocess, sys, time
import xml.etree.ElementTree as ET

package, folder = sys.argv[1:]

def adb(*a):
    return subprocess.run(["adb", *a], capture_output=True, timeout=60).stdout.decode(errors="replace")

def words():
    """Every word on the screen, with the middle of its place."""
    adb("shell", "uiautomator", "dump", "/sdcard/tour.xml")
    found = {}
    try:
        tree = ET.fromstring(adb("exec-out", "cat", "/sdcard/tour.xml"))
    except ET.ParseError: # the phone was still writing it
        return found
    for node in tree.iter("node"):
        x1, y1, x2, y2 = map(int, re.findall(r"-?\d+", node.get("bounds")))
        for t in (node.get("text"), node.get("content-desc")):
            if t:
                found[t] = ((x1 + x2) // 2, (y1 + y2) // 2)
    return found

def wait(word):
    end = time.monotonic() + 40
    while True:
        seen = words()
        if word in seen:
            return seen[word]
        if time.monotonic() > end:
            subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-stuck.png", shell=True)
            sys.exit(f"tour: never saw '{word}', only {sorted(seen)}")

def tap(word):
    x, y = wait(word)
    adb("shell", "input", "tap", str(x), str(y))

adb("logcat", "-c")
adb("shell", "am", "force-stop", package)
adb("shell", "am", "start", "-W", "-n", f"{package}/.MainActivity")
wait("Library")
time.sleep(2)
if "No more tips" in words(): # shown once, so the timing before this may have used it up
    tap("No more tips")
# Each page, and something on it that only the engine or its database can fill in.
for page, proof in (("Library", "All Songs"), ("EQ", "Preamp"), ("Search", None), ("Menu", "Headphone corrections")):
    tap(page)
    time.sleep(2)
    if "No more tips" in words():
        tap("No more tips")
        time.sleep(1)
    subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-{page}.png", shell=True)
    if proof:
        wait(proof)
    if "mInputShown=true" in adb("shell", "dumpsys", "input_method"): # the keyboard covers the bottom row, so put it away like a person would
        adb("shell", "input", "keyevent", "BACK")
        time.sleep(1)
log = adb("logcat", "-d")
bad = [l for l in log.splitlines() if re.search(r"FATAL EXCEPTION|Fatal signal|UnsatisfiedLink|NoSuchMethodError", l)]
if bad or not adb("shell", "pidof", package).strip():
    sys.exit("tour: the finished kind of build crashed\n" + "\n".join(bad))
print("MEASURE finished build: Library, EQ, Search and Menu opened and filled in, no crash")
