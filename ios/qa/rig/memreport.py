#!/usr/bin/env python3
# Summarises a rig memory log (run.sh's memlog.csv): the start, peak and end of each column, the
# growth per hour over the run's second half, and the memory at each room change or mark.
#   python3 -I ios/qa/rig/memreport.py memlog.csv [--marks]
import csv, sys

rows = list(csv.DictReader(open(sys.argv[1])))
if not rows:
    sys.exit("empty log")
cols = ["rss_kb", "rss_anon_kb", "rdram_rss_kb", "heap_in_use_kb", "heap_mapped_kb", "threads", "fds"]
t = [float(r["seconds"]) for r in rows]
print(f"{len(rows)} samples over {t[-1] - t[0]:.0f} s, {rows[-1]['game_frames']} game frames")
half = len(rows) // 2
for c in cols:
    v = [int(r[c]) for r in rows]
    line = f"  {c:15} start {v[0]:>9}  peak {max(v):>9}  end {v[-1]:>9}"
    if c.endswith("_kb") and len(rows) > 4 and t[-1] > t[half]:
        # Least squares slope over the second half, so the load at the start doesn't count as growth.
        xs, ys = t[half:], v[half:]
        mx, my = sum(xs) / len(xs), sum(ys) / len(ys)
        den = sum((x - mx) ** 2 for x in xs) or 1
        slope = sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / den
        line += f"  2nd half {slope * 3600 / 1024:+8.1f} MB/h"
    print(line)
if "--marks" in sys.argv:
    for r in rows:
        if r["mark"]:
            print(f"  {float(r['seconds']):7.1f}s room {r['room']} rss {int(r['rss_kb'])//1024:5} MB "
                  f"rdram {int(r['rdram_rss_kb'])//1024:4} MB heap {int(r['heap_in_use_kb'])//1024:5} MB  {r['mark']}")
