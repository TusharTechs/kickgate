#!/usr/bin/env bash
# Open the Kickgate Console. It is a static page: recorded incidents and evidence come
# from data.js beside it (no QNX licence, server or network needed); live mode polls
# stations' kgwebd endpoints (default http://127.0.0.1:8177).
#   console/open.sh                       recorded incidents
#   console/open.sh live 8177 8178 8179   live, one kgwebd port per station
f="$(cd "$(dirname "$0")" && pwd)/index.html"
if [[ "${1:-}" == live ]]; then
  shift; ports=("${@:-8177}"); urls=""
  for p in "${ports[@]}"; do urls+="${urls:+,}http://127.0.0.1:$p"; done
  url="file://$f?stations=$urls#live"
else
  url="file://$f"
fi
{ command -v open >/dev/null && open "$url"; } || { command -v xdg-open >/dev/null && xdg-open "$url"; } || echo "open $url in a browser"
