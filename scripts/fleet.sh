#!/usr/bin/env bash
# Boot a small fleet of Kickgate stations (QNX 8.0 in QEMU), each with its own name,
# ssh port and kgwebd port, then point the Kickgate Console at them.
#   scripts/fleet.sh start [n]     boot n stations (default 3), WDT_ACTION=reset
#   scripts/fleet.sh status        which stations answer
#   scripts/fleet.sh stop          shut them down
# Station i: ssh on 2300+i, kgwebd on 8177+i (bound to 127.0.0.1 on the host).
set -uo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
NAMES=(weather-mast-07 river-gauge-12 telecom-site-03 rail-signal-21 pump-station-05)
img="$here/run/image-kg/output/disk-qemu"
cmd="${1:-start}"; n="${2:-3}"
(( n >= 1 && n <= ${#NAMES[@]} )) || { echo "n must be 1..${#NAMES[@]}" >&2; exit 2; }

tssh() { SSH_PORT=$((2300 + $1)) "$here/scripts/tssh.sh" "${@:2}"; }

case "$cmd" in
start)
  [[ -f "$img" ]] || { echo "build the image first: tools/build-image.sh" >&2; exit 1; }
  for ((i = 0; i < n; i++)); do
    name=${NAMES[$i]}; rd="$here/run/fleet/$name"; mkdir -p "$rd"
    cp "$img" "$rd/disk.raw"
    SSH_PORT=$((2300 + i)) WEB_PORT=$((8177 + i)) WDT_ACTION=reset \
      nohup "$here/scripts/run-qemu.sh" "$rd/disk.raw" "fleet/$name" > "$rd/qemu-stdout.txt" 2>&1 &
    echo "$name: booting (ssh 2300+$i, kgwebd http://127.0.0.1:$((8177 + i)))"
  done
  for ((i = 0; i < n; i++)); do
    name=${NAMES[$i]}
    for _ in $(seq 1 120); do tssh $i true >/dev/null 2>&1 && break; sleep 3; done
    tssh $i "echo $name > /data/kickgate/station.name" && echo "$name: up"
  done
  ports=""; for ((i = 0; i < n; i++)); do ports+=" $((8177 + i))"; done
  echo "console: console/open.sh live$ports"
  ;;
status)
  for ((i = 0; i < ${#NAMES[@]}; i++)); do
    r=$(curl -s -m 2 "http://127.0.0.1:$((8177 + i))/v1/status" | head -c 120) && [[ -n "$r" ]] && echo "$((8177 + i)): $r"
  done; true
  ;;
stop)
  pkill -f "run/fleet/.*/disk.raw" && echo "fleet stopped" || echo "no fleet running"
  ;;
*) echo "usage: fleet.sh start [n] | status | stop" >&2; exit 2 ;;
esac
