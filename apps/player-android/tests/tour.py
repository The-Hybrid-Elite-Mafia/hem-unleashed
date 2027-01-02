# HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
"""Uses the finished kind of build by hand, the way a person would: finds words on the screen and taps them.   tour.py <package> <folder for pictures>"""
import re, subprocess, sys, time
import xml.etree.ElementTree as ET

package, folder = sys.argv[1:]

def adb(*a):
    return subprocess.run(["adb", *a], capture_output=True, timeout=60).stdout.decode(errors="replace")

def words(top=False):
    """Every word on the screen, with the middle of its place. When a word is there twice: the lowest one, or the top one."""
    adb("shell", "uiautomator", "dump", "/sdcard/tour.xml")
    found = {}
    try:
        tree = ET.fromstring(adb("exec-out", "cat", "/sdcard/tour.xml"))
    except ET.ParseError: # the phone was still writing it
        return found
    for node in tree.iter("node"):
        x1, y1, x2, y2 = map(int, re.findall(r"-?\d+", node.get("bounds")))
        for t in (node.get("text"), node.get("content-desc")):
            if t and not (top and t in found):
                found[t] = ((x1 + x2) // 2, (y1 + y2) // 2)
    # A virtual phone that draws without a graphics chip can choke as a whole. Say who, and go on like a person would.
    if "Wait" in found and "Close app" in found:
        print("MEASURE note:", [t for t in found if "responding" in t])
        adb("shell", "input", "tap", *map(str, found["Wait"])); time.sleep(5)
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

def alive():
    return any(adb("shell", "pidof", package).strip() or time.sleep(2) for _ in range(5)) # adb sometimes says nothing at all

if folder == "settle": # let the phone catch its breath, with no question of its own left on the screen
    calm = 0
    for _ in range(20):
        calm = 0 if "Wait" in words() else calm + 1
        if calm > 3: break
        time.sleep(3)
    sys.exit()

def tap(word):
    x, y = wait(word)
    adb("shell", "input", "tap", str(x), str(y))

adb("logcat", "-c")
adb("shell", "settings", "put", "secure", "immersive_mode_confirmations", "confirmed") # the phone tells once how to leave full screen; the picture must not be under it
adb("shell", "am", "force-stop", package)
adb("shell", "am", "start", "-W", "-n", f"{package}/.MainActivity")
for _ in range(40): # the first start shows tips over everything; the timing before this may have used them up
    seen = words()
    if "No more tips" in seen or "Library" in seen:
        break
time.sleep(2)
if "No more tips" in words():
    tap("No more tips")
    time.sleep(1)
wait("Library")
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
def crashed():
    log = adb("logcat", "-d")
    lines = log.splitlines()
    # Only what our own app wrote: other apps on the phone have troubles of their own.
    ours = set(re.findall(rf"Start proc (\d+):{re.escape(package)}/", log)) | set(adb("shell", "pidof", package).split())
    bad = [n for n, l in enumerate(lines) if re.search(r"FATAL EXCEPTION|Fatal signal|UnsatisfiedLink|NoSuchMethodError", l) and (l.split() + [""] * 3)[2] in ours]
    if bad or not alive():
        subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-crash.png", shell=True)
        sys.exit("tour: the finished kind of build crashed\n" + "\n".join(lines[bad[0]:bad[0] + 45] if bad else lines[-60:]))
crashed()
print("MEASURE finished build: Library, EQ, Search and Menu opened and filled in, no crash")

# The way the owner uses it: a loud song playing, the equalizer open, everything pushed up, and staying there.
import math, os, struct, tempfile, wave
with tempfile.TemporaryDirectory() as t:
    f = os.path.join(t, "Loud test.wav")
    with wave.open(f, "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100)
        one = b"".join(struct.pack("<hh", v, v) for v in (int(32000 * max(-1, min(1, 1.6 * math.sin(i * .03) + .6 * math.sin(i * .31)))) for i in range(44100)))
        w.writeframes(one * 180)
    adb("shell", "mkdir", "-p", "/sdcard/Music"); adb("push", f, "/sdcard/Music/Loud test.wav")
    for n in range(1, 5): # four more, to be found and deleted together later
        g = os.path.join(t, f"Extra {n}.wav")
        with wave.open(g, "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(8000); w.writeframes(bytes(16000 * 125)) # long enough not to be left out as a mere sound
        adb("push", g, f"/sdcard/Music/Extra {n}.wav")
    for place, seconds in (("Music/Cut 119", 119), ("Music/Cut 120", 120), ("Ringtones/Long ring", 125), ("Recordings/Voice Recorder/Memo", 125), ("Download/Handed over", 90), ("Music/Kit/0 Whole", 125), ("Music/Kit/9 Bass", 125), ("Music/Kit/10 Drums", 125)):
        g = os.path.join(t, "x.wav")
        with wave.open(g, "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(8000); w.writeframes(bytes(16000 * seconds))
        adb("shell", "mkdir", "-p", f"'/sdcard/{os.path.dirname(place)}'"); adb("push", g, f"/sdcard/{place}.wav")
        adb("shell", "am", "broadcast", "-a", "android.intent.action.MEDIA_SCANNER_SCAN_FILE", "-d", f"'file:///sdcard/{place.replace(' ', '%20')}.wav'") # old Androids learn of it this way
adb("shell", "content", "call", "--uri", "content://media", "--method", "scan_volume", "--arg", "external_primary"); time.sleep(5) # and new ones this way: an app only sees what the phone knows
tap("Menu"); tap("Music folders"); tap("Find all music on this phone"); time.sleep(6)
tap("Library"); wait("Cut 120"); seen = words()
wrong = [w for w in seen if w in ("Cut 119", "Long ring", "Memo", "Handed over", "0 Whole", "9 Bass", "10 Drums")]
if wrong: sys.exit(f"tour: these should be left out: {wrong}")
tap("Menu"); tap("Music folders"); time.sleep(2)
told = [w for w in words() if w.startswith("Left out: ")]
if not told or "2 shorter than 2:00" not in told[0] or "not music" not in told[0]: sys.exit(f"tour: what was left out is not told: {sorted(words())}")
print("MEASURE finished build: 120 seconds in; 119 seconds, a ringtone and a voice recording out;", told[0])
if "3 stems" not in told[0]: sys.exit("tour: the stems are not told")
tap("See what is left out"); tap("Stems 3"); wait("10 Drums.wav"); tap("Pick all"); wait("Delete 3")
subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-left-out.png", shell=True)
tap("Delete 3"); wait("Delete 3 files from the phone?"); tap("Delete for good"); time.sleep(3); seen = words()
for yes in ("Allow", "Delete", "Move to trash"):
    if yes in seen: adb("shell", "input", "tap", *map(str, seen[yes])); break
wait("Stems 0"); crashed()
if adb("shell", "ls", "/sdcard/Music/Kit").strip() or "Cut 119" not in adb("shell", "ls", "/sdcard/Music"): sys.exit("tour: the wrong files went: " + adb("shell", "ls", "-R", "/sdcard/Music"))
print("MEASURE finished build: stems left out, seen on their page and deleted together, nothing else went")
row = [l for l in adb("shell", "content", "query", "--uri", "content://media/external/audio/media", "--projection", "_id:_data").splitlines() if "Handed over" in l]
if row: # a short file, handed over by another app
    adb("shell", "am", "start", "-W", "-a", "android.intent.action.VIEW", "-d", "content://media/external/audio/media/" + re.search(r"_id=(\d+)", row[0])[1], "-t", "audio/x-wav", "-n", f"{package}/.MainActivity")
    wait("Handed over"); wait("Pause"); crashed()
    subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-handed-over.png", shell=True)
    print("MEASURE finished build: a short file handed over by another app plays")
else: print("MEASURE note: the phone's own list does not have the pushed file, so handing it over was not tried")
adb("shell", "rm", "-f", *[f"'/sdcard/{p}.wav'" for p in ("Music/Cut 119", "Music/Cut 120", "Download/Handed over", "Ringtones/Long ring", "Recordings/Voice Recorder/Memo")])
tap("Library"); tap("Loud test"); time.sleep(3)
for turn in range(3): # opening it again and again
    tap("Library"); time.sleep(1); tap("EQ"); time.sleep(2)
crashed()
for word, (x, y) in words().items():
    if word.endswith(" hertz"):
        adb("shell", "input", "swipe", str(x), str(y), str(x), str(max(1, y - 900)), "250")
time.sleep(1)
subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-eq-up.png", shell=True)
time.sleep(6)
crashed()
for page in ("Tone", "Reverb", "EQ"):
    x, y = words(top=True)[page]; adb("shell", "input", "tap", str(x), str(y)); time.sleep(2)
tap("Equalizer menu"); tap("Use free bands")
for n in range(10): # a headphone correction has ten
    tap("Add band")
time.sleep(3)
for turn in range(12): # there and back, again and again, with a push along the bands
    tap("Library"); time.sleep(.5); tap("EQ"); time.sleep(1)
    adb("shell", "input", "swipe", "900", "1100", "200", "1100", "200")
    crashed()
subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-eq-bands.png", shell=True)
crashed()
print("MEASURE finished build: equalizer with a loud song, all up, every page and free bands, no crash")

# The visuals: on the equalizer page, full screen, back, and on the main screen.
tap("Visuals"); time.sleep(20); wait("Nope")
subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-visuals-eq.png", shell=True)
crashed()
tap("Full screen"); time.sleep(8)
subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-visuals-full.png", shell=True)
crashed()
adb("shell", "input", "keyevent", "BACK"); wait("Reverb"); adb("shell", "input", "keyevent", "BACK"); time.sleep(3)
subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-visuals.png", shell=True)
crashed()
print("MEASURE finished build: visuals on the equalizer page, full screen and back, no crash")

# Many songs out at once: search, select all, delete, and say yes to the phone's own question. The song that plays stays.
def music():
    return adb("shell", "ls", "/sdcard/Music")
if music().count("Extra") != 4: sys.exit("tour: the extra songs are not there: " + music())
tap("Library"); time.sleep(1); x, y = words(top=True)["Loud test"]; adb("shell", "input", "tap", str(x), str(y)); time.sleep(2) # from its start, so it is still the one playing at the end
tap("Library"); time.sleep(1); tap("Search"); time.sleep(2); adb("shell", "input", "text", "Extra"); time.sleep(2)
if "Nothing found" in words(): # does the phone itself know these files? Have it look, then have the player look again
    def known(): return [l for l in adb("shell", "content", "query", "--uri", "content://media/external/file", "--projection", "_data").splitlines() if "/Music/" in l]
    print("MEASURE note: songs not found. The phone's own list:", known())
    adb("shell", "content", "call", "--uri", "content://media", "--method", "scan_volume", "--arg", "external_primary"); time.sleep(5)
    print("MEASURE note: after the phone looked again:", known())
    adb("shell", "input", "keyevent", "BACK"); time.sleep(1); tap("Menu"); tap("Music folders"); tap("Find all music on this phone"); time.sleep(6)
    tap("Search"); time.sleep(2)
    if "Extra" not in words(): adb("shell", "input", "text", "Extra"); time.sleep(2)
    print("MEASURE note: and the player then", "still finds nothing" if "Nothing found" in words() else "finds them")
tap("Select from these songs"); tap("Select all"); wait("Select none")
subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-select-all.png", shell=True)
tap("4 picked"); time.sleep(1)
if "Delete from the phone" not in words(): adb("shell", "input", "swipe", "540", "1700", "540", "700", "300"); time.sleep(1)
tap("Delete from the phone"); wait("Delete 4 songs from the phone?"); tap("Delete for good"); time.sleep(1)
subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-asked.png", shell=True); time.sleep(3)
seen = words()
for yes in ("Allow", "Delete", "Move to trash"):
    if yes in seen:
        print("MEASURE note: the phone asked:", sorted(seen)[:8]); adb("shell", "input", "tap", *map(str, seen[yes])); break
time.sleep(5)
subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-deleted.png", shell=True)
crashed()
if "Extra" in music() or "Loud test" not in music(): sys.exit(f"tour: after deleting, the folder holds: {music().split(chr(10))}, the phone showed {sorted(seen)}")
subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-after.png", shell=True)
tap("Library"); time.sleep(1); adb("shell", "input", "keyevent", "BACK"); time.sleep(2); tap("Library"); time.sleep(1)
if any(re.fullmatch(r"Extra \d", w) for w in words()): sys.exit("tour: deleted songs are still in the list")
print("MEASURE finished build: four songs found, selected at once and deleted, the one playing is still there")

# Closing it for real: nothing of it is left running, and the next start has the same song and no complaint.
tap("Menu"); tap("Close the player"); time.sleep(5)
left = [adb("shell", "pidof", package).strip() for _ in range(3) if not time.sleep(1)]
if all(left): sys.exit("tour: still running after closing: " + left[-1])
time.sleep(5)
if adb("shell", "pidof", package).strip() and adb("shell", "pidof", package).strip(): sys.exit("tour: came back by itself after closing")
if f"pkg={package}" in adb("shell", "dumpsys", "notification", "--noredact").split("Notification List")[-1].split("mArchive")[0]: sys.exit("tour: the notification is still there after closing")
adb("shell", "am", "start", "-W", "-n", f"{package}/.MainActivity")
wait("Library"); time.sleep(3); seen = words()
if "The player closed by itself" in seen: sys.exit("tour: closing it counts as a crash")
if "Loud test" not in seen: sys.exit(f"tour: the song is gone after closing: {sorted(seen)}")
print("MEASURE finished build: closed from the menu, nothing left running, the song is still there")

# When it does close by itself, the next start must say why.
if int(adb("shell", "getprop", "ro.build.version.sdk").strip()) >= 31:
    adb("root"); time.sleep(3); adb("wait-for-device")
    adb("shell", "kill", "-SEGV", adb("shell", "pidof", package).strip()); time.sleep(5)
    adb("shell", "am", "start", "-W", "-n", f"{package}/.MainActivity")
    wait("The player closed by itself")
    subprocess.run(f"adb exec-out screencap -p > {folder}/0-tour-why.png", shell=True)
    said = max(words(), key=len)
    # The signal, the thread, and at least three places in the code, each a file and a number. Whose file depends on what it was doing.
    if "SIGSEGV" not in said or "Thread: " not in said or len(re.findall(r"^ \S.* [0-9a-f]{4,} ", said, re.M)) < 3:
        sys.exit("tour: the reason is not told: " + said)
    print("MEASURE finished build: a crash is told at the next start")
