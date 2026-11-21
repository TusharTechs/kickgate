#!/usr/bin/env bash
# Open the Kickgate replay. It is a static page that reads data.js beside it: no QNX
# licence, server or network needed. Falls back to printing the path.
f="$(cd "$(dirname "$0")" && pwd)/index.html"
{ command -v open >/dev/null && open "$f"; } || { command -v xdg-open >/dev/null && xdg-open "$f"; } || echo "open $f in a browser"
