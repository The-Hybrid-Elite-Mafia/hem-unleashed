#!/usr/bin/env python3
"""HEM Unleashed. GPL-3.0-or-later. Listens to the virtual phone's recorded speaker while RealSoundTest.forTheRecording plays, and checks the levels.
A slow computer leaves gaps in the recording, so only whole, undistorted hundredths of a second of the tone count (a pure tone peaks 3 dB over its average)."""
import array, collections, math, sys
file = open(sys.argv[1], 'rb').read()
rate = int.from_bytes(file[24:28], 'little')
x = array.array('h'); x.frombytes(file[44:44 + (len(file) - 44) // 4 * 4])
x = x[::2]
n = rate // 50
db = lambda v: 20 * math.log10(max(v, 1) / 32768)
parts, run, quiet = [], [], 0
for i in range(0, len(x) - n, n):
    b = x[i:i + n]; r = math.sqrt(sum(v * v for v in b) / n)
    if r > 20: run.append((db(r), db(max(map(abs, b))))); quiet = 0
    else:
        quiet += 1
        if quiet == 30:
            if len(run) >= 40: parts.append(run)
            run = []
if len(run) >= 40: parts.append(run)
rms, peak = [], []
for i, q in enumerate(parts):
    q = q[50:]  # the first second is the change settling
    clean = [(r, p) for r, p in q if abs(p - r - 3.01) < .1]
    common = collections.Counter(round(r, 1) for r, _ in clean).most_common(1)
    ok = common and common[0][1] >= 5
    rms.append(common[0][0] if ok else float('nan')); peak.append(max((p for r, p in clean if abs(r - common[0][0]) < .1)) if ok else float('nan'))
    print(f'part {i}: average {rms[-1]:.1f} dB, peak {peak[-1]:.1f} dB, seen {common[0][1] if common else 0} times, {len(clean)} clean of {len(q)}')
if len(parts) != 10: sys.exit(f'FAIL: wanted 10 parts, heard {len(parts)}')
bad = 0
for k, name in ((0, 'everything'), (5, 'one app')):
    for what, ok in ((f'{name}: +6 dB is +6 dB', abs(rms[k + 1] - rms[k] - 6) < .5), (f'{name}: limiter holds a steady tone under full', -3 < peak[k + 2] < -.1),
                     (f'{name}: +20 dB comes through whole at low volume', abs(rms[k + 4] - rms[k + 3] - 20) < .7)):
        print('ok  ' if ok else 'FAIL', what); bad += not ok
sys.exit(bad > 0)
