#!/usr/bin/env python3
# HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
"""Uses the test app on a virtual phone like a person would.   try.py <folder for pictures> <a song file>"""
import re, subprocess, sys, time
P = "com.hybridelitemafia.unleashed.truck3d"; out, song = sys.argv[1:3]; bad = []
def adb(*a, t=60): return subprocess.run(["adb", *a], capture_output=True, text=True, timeout=t).stdout
def sh(*a, t=60): return adb("shell", *a, t=t)
def shot(n):
    with open(f"{out}/{n}.png", "wb") as f: f.write(subprocess.run(["adb", "exec-out", "screencap", "-p"], capture_output=True, timeout=90).stdout)
def log(): return adb("logcat", "-d", "-s", "HEM3D:*", "AndroidRuntime:E", "DEBUG:*", "libc:F", "Filament:*")
def pid(): return sh("pidof", P).strip()
def check(name, ok, more=""): print(("ok    " if ok else "FAIL  ") + name, more, flush=True); ok or bad.append(name)
def find(text, what="text"):
    for _ in range(4):
        sh("uiautomator", "dump", "/sdcard/u.xml", t=90); x = sh("cat", "/sdcard/u.xml")
        m = re.search(what + r'="' + re.escape(text) + r'"[^>]*bounds="\[(\d+),(\d+)\]\[(\d+),(\d+)\]"', x)
        if m: a, b, c, d = map(int, m.groups()); return (a + c) // 2, (b + d) // 2
        time.sleep(2)
def tap(text):
    at = find(text); check(f"the button {text} is there", bool(at)); at and sh("input", "tap", *map(str, at)); return at
def lines(): return [tuple(map(float, m)) for m in re.findall(r"HEM3D *: ([\d.]+) a second, slowest (\d+) ms.*?drawn at ([\d.]+) of.*?level (\d), gaps (\d+)", log())]
# These phones have no graphics chip: a small screen, or one picture takes them seconds.
sh("wm", "size", "432x960"); sh("wm", "density", "168"); sh("settings", "put", "secure", "immersive_mode_confirmations", "confirmed"); time.sleep(5)
adb("push", song, "/sdcard/Download/Test Song.flac"); adb("logcat", "-c"); sh("am", "start", "-W", "-n", f"{P}/.Main")
for _ in range(60):
    if lines(): break
    time.sleep(2)
check("the scene draws", bool(lines()), re.findall(r"scene ready.*", log())[:1]); first = pid(); time.sleep(4); shot("1-start")
tap("Our beat"); t = time.time()
while time.time() - t < 150 and sum(x[0] >= .8 for x in lines()) < 8: time.sleep(4)
print(f"note  pictures after {time.time() - t:.0f} s"); shot("2-beat"); n = lines(); check("pictures while the beat plays", sum(x[0] > 0 for x in n) > 5, n[-3:]); gaps = n[-1][4] if n else -1
size = tuple(map(int, re.findall(r"(\d+)x(\d+)", sh("wm", "size"))[-1])); w, h = size
sh("input", "swipe", str(w * 2 // 10), str(h // 2), str(w * 8 // 10), str(h // 2), "900"); time.sleep(3); shot("3-dragged"); check("still there after dragging", pid() == first)
sh("input", "swipe", str(w // 2), str(h * 4 // 10), str(w // 2), str(h * 6 // 10), "700"); time.sleep(3); shot("4-from-above")
tap("Pause"); time.sleep(24); check("Pause turns into Play", bool(find("Play"))); a = len(lines()); time.sleep(5); check("paused: nothing is drawn any more", len(lines()) == a); shot("5-paused")
tap("Play"); time.sleep(6); check("goes on", len(lines()) > a)
sh("settings", "put", "system", "accelerometer_rotation", "0"); sh("settings", "put", "system", "user_rotation", "1"); time.sleep(12); shot("7-sideways"); check("turned sideways", pid() == first)
sh("settings", "put", "system", "user_rotation", "0"); time.sleep(8); tap("Speed: 60"); time.sleep(5); check("full speed is on", bool(find("Speed: full")))
tap("Licenses"); time.sleep(12); shot("8-licenses"); check("the licenses open", bool(find("OK"))); sh("input", "keyevent", "BACK"); time.sleep(2)
sh("content", "call", "--uri", "content://media", "--method", "scan_volume", "--arg", "external_primary"); sh("am", "broadcast", "-a", "android.intent.action.MEDIA_SCANNER_SCAN_FILE", "-d", "file:///sdcard/Download/Test%20Song.flac"); time.sleep(4)
tap("Pick a song"); time.sleep(8); shot("9-picker"); at = find("Test Song.flac") or find("Test Song")
if not at:  # not among the newest ones: look in the folder itself
    menu = find("Show roots", "content-desc"); menu and sh("input", "tap", *map(str, menu)); time.sleep(5); d = find("Downloads"); d and sh("input", "tap", *map(str, d)); time.sleep(6); shot("9-folder"); at = find("Test Song.flac") or find("Test Song")
check("the phone's chooser shows the song", bool(at))
if not at: sh("input", "keyevent", "BACK"); time.sleep(3); sh("input", "keyevent", "BACK")
else: sh("input", "tap", *map(str, at)); time.sleep(12); check("the picked song is named", bool(find("Test Song"))); check("the picked song plays", bool(find("Pause"))); shot("10-song")
# Last, because Android 17's own system falls over here on virtual phones
sh("input", "keyevent", "HOME"); time.sleep(12); a = len(lines()); time.sleep(4); check("out of sight: nothing is drawn", len(lines()) == a and pid() == first); sh("am", "start", "-W", "-n", f"{P}/.Main"); time.sleep(8); check("back again", pid() == first and bool(find("Play"))); tap("Play"); time.sleep(5); shot("6-back"); check("draws again", len(lines()) > a)
check("never fell over", pid() == first and "FATAL" not in log()); n = lines(); check("no failed song", "song failed" not in log())
print("MEASURE a second:", " ".join(f"{x[0]:.1f}" for x in n[-40:])); print("MEASURE sound gaps", n[-1][4] if n else "?", "level", n[-1][3] if n else "?")
open(f"{out}/log.txt", "w").write(adb("logcat", "-d")); print("bad:", bad); sys.exit(bool(bad))
