#!/usr/bin/env python3
"""Report SVG text that runs past the box it starts in, as Chrome lays it out.
    check_svg_fit.py <file.svg> [<file.svg> ...]      exit 1 if anything overflows"""
import html, os, re, subprocess, sys, tempfile

CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
SCRIPT = """
<script>
const out = [];
const svg = document.querySelector('svg');
const rects = [...svg.querySelectorAll('rect')].map(r => r.getBBox()).filter(b => b.width < 1150);
for (const t of svg.querySelectorAll('text:not([transform])')) {
  const b = t.getBBox();
  const x0 = +t.getAttribute('x'), y0 = +t.getAttribute('y');
  const anchor = t.getAttribute('text-anchor');
  const sx = anchor === 'middle' ? x0 : x0 + 1;
  const box = rects.filter(r => sx >= r.x && sx <= r.x + r.width && y0 >= r.y && y0 <= r.y + r.height)
                   .sort((a, b) => a.width * a.height - b.width * b.height)[0];
  if (box && (b.x + b.width > box.x + box.width - 2 || b.x < box.x + 1))
    out.push(`OVERFLOW by ${Math.round(b.x + b.width - (box.x + box.width))}: "${t.textContent.trim().slice(0, 70)}"`);
}
document.body.setAttribute('data-result', out.length ? out.join('\\n') : 'OK');
</script>"""

bad = 0
for path in sys.argv[1:]:
    svg = open(path).read()
    page = tempfile.NamedTemporaryFile("w", suffix=".html", delete=False)
    page.write("<!doctype html><html><body style='margin:0'>" + svg + SCRIPT + "</body></html>")
    page.close()
    dom = subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--dump-dom", "--virtual-time-budget=1500", "file://" + page.name],
                         capture_output=True, text=True).stdout
    os.unlink(page.name)
    m = re.search(r'data-result="([^"]*)"', dom)
    res = html.unescape(m.group(1)) if m else "no result"
    print(f"{path}: {res}")
    bad += res != "OK"
sys.exit(1 if bad else 0)
