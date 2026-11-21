#!/usr/bin/env bash
# Open the Kickgate replay in a browser. Needs only Python 3 (no QNX licence, no network).
cd "$(dirname "$0")" && echo "Kickgate replay: http://localhost:8787/" && exec python3 -m http.server 8787 --bind 127.0.0.1
