#!/usr/bin/env python3
"""YouTube captions (SRT) from the timeline's sentence cues.  captions.py <timeline.json> <out.srt>"""
import json, sys
d = json.load(open(sys.argv[1]))
ts = lambda x: f"{int(x // 3600):02d}:{int(x % 3600 // 60):02d}:{int(x % 60):02d},{int(round(x % 1 * 1000)):03d}"
out, n = [], 0
for s in d["scenes"]:
    for c in s["sentences"]:
        n += 1
        a = s["start"] + c["t"]
        out.append(f"{n}\n{ts(a)} --> {ts(a + c['d'] + 0.2)}\n{c['text']}\n")
open(sys.argv[2], "w").write("\n".join(out))
print(n, "captions")
