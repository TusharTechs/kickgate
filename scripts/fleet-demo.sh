#!/usr/bin/env bash
# A scripted incident on each fleet station (run after scripts/fleet.sh start 3), for
# watching in the Kickgate Console. Uses only Kickgate's own test tools on the target.
#   station 0  a runaway job at priority 20: named, demoted, nothing restarted
#   station 1  a persistent livelock: restarts, hardware reset, cause read back,
#              degraded mode after 3 resets
#   station 2  the watchdog driver is killed: slm restarts it, it adopts the timer
#   scripts/fleet-demo.sh [clear]      (clear removes the persistent fault)
set -uo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
tssh() { SSH_PORT=$((2300 + $1)) "$here/scripts/tssh.sh" "${@:2}"; }
if [[ "${1:-}" == clear ]]; then tssh 1 'kgctl clear uplink'; exit 0; fi
tssh 0 'nohup logpack -p 20 -t 2 -s 600 >/dev/null 2>&1 &' && echo "weather-mast-07: runaway log-compression job started"
sleep 8
tssh 1 'kgctl fault uplink livelock persistent >/dev/null; kgctl inject uplink livelock >/dev/null' && echo "river-gauge-12: persistent livelock"
sleep 8
tssh 2 'slay -9 -f qwdtd; true' && echo "telecom-site-03: watchdog driver killed"
