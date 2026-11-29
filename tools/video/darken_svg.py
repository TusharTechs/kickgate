#!/usr/bin/env python3
"""The video's dark version of the README architecture diagram (same layout, dark palette).
    darken_svg.py docs/media/architecture.svg tools/video/remotion/public/architecture-dark.svg"""
import re, sys

s = open(sys.argv[1]).read()
s = re.sub(r'(<(?:text|tspan)[^>]*?)fill="#0B1622"', r'\1fill="#ECEFF2"', s)   # ink text -> light text
s = re.sub(r'(<rect[^>]*?)fill="#0B1622"', r'\1fill="#0A2033"', s)              # dark panels stay dark
s = s.replace('stroke="#0B1622"', 'stroke="#ECEFF2"')
for a, b in [('rx="18" fill="#F6F4EE"', 'rx="18" fill="#0F1D2B"'), ('fill="#FFFFFF"', 'fill="#13212F"'), ('fill="#E8F6F2"', 'fill="#12302C"'),
             ('fill="#FDECEA"', 'fill="#3A1E1E"'), ("#D3CEC1", "#2C445B"), ("#E2DED3", "#22364A"), ("#2E3E4E", "#B7C3CE"),
             ("#7A1F18", "#FF8A80"), ("#087060", "#19B39A"), ("#8F5400", "#F5A623"), ("#2F5FB3", "#7FB2FF")]:
    s = s.replace(a, b)
open(sys.argv[2], "w").write(s)
