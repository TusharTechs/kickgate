#!/usr/bin/env bash
# E1 runner. Thresholds: scenarios/e1/thresholds.toml (pre-registered).
#   experiments/e1/run-e1.sh pause <run-no>   criteria 2 and 3 (one run)
#   experiments/e1/run-e1.sh reset <run-no>   criterion 4 (one run)
# Needs: out/wdt-probe built, run/image/output/disk-qemu built, run/ssh key.
set -euo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
mode="${1:?pause|reset}"; n="${2:?run number}"
T1=1000 T2=1000 KICK_MS=500
KICKS_PAUSE=45   # 45 x 0.5 s = 22.5 s >= 10 timeout periods of ~1.97 s
KICKS_RESET=6
id="e1-$mode-$n"; rd="$here/run/$id"
rm -rf "$rd"; mkdir -p "$rd"
cp "$here/run/image/output/disk-qemu" "$rd/disk.raw"

port=$((2300 + n))
action=$mode
export SSH_PORT=$port MACHINE=pc ICOUNT=1 WDT_ACTION=$action TRACE=$([[ $mode == pause ]] && echo 1 || echo 0)
"$here/scripts/run-qemu.sh" "$rd/disk.raw" "$id" > "$rd/qemu-stdout.txt" 2>&1 &
qpid=$!
python3 "$here/experiments/e1/qmp_log.py" "$rd/qmp.sock" "$rd/qmp-events.jsonl" --timeout 1200 &
lpid=$!

ssh_t() { SSH_PORT=$port "$here/scripts/tssh.sh" "$@"; }
for i in $(seq 1 120); do ssh_t 'true' >/dev/null 2>&1 && break; sleep 2; done
ssh_t --put "$here/out/wdt-probe" /data/wdt-probe >/dev/null
ssh_t 'chmod +x /data/wdt-probe; rm -f /data/wdt-probe.record'
ssh_t '/data/wdt-probe info' > "$rd/info.txt"
bar0=$(grep -o 'BAR0=0x[0-9a-f]*' "$rd/info.txt" | cut -d= -f2)
echo "{\"bar0\":\"$bar0\",\"t1\":$T1,\"t2\":$T2,\"kick_ms\":$KICK_MS}" > "$rd/params.json"

if [[ $mode == pause ]]; then
  # The VM pauses when the watchdog acts; ssh then stalls, so bound it.
  ( ssh_t "/data/wdt-probe run $T1 $T2 $KICK_MS $KICKS_PAUSE" > "$rd/probe.txt" 2>&1 & echo $! > "$rd/ssh.pid" )
  for i in $(seq 1 600); do
    grep -q '"WATCHDOG"' "$rd/qmp-events.jsonl" 2>/dev/null && break; sleep 1
  done
  sleep 2
  kill "$(cat "$rd/ssh.pid")" 2>/dev/null || true
  python3 "$here/experiments/e1/check_trace.py" "$rd/qemu-trace.log" "$bar0" --kicks "$KICKS_PAUSE" > "$rd/trace-verdict.json" || true
else
  ssh_t "/data/wdt-probe run $T1 $T2 $KICK_MS $KICKS_RESET" > "$rd/probe.txt" 2>&1 &
  # Reboot evidence per thresholds: a second boot banner on the serial console.
  for i in $(seq 1 600); do
    boots=$(grep -c "Startup complete" "$rd/serial.log" 2>/dev/null || true)
    (( ${boots:-0} >= 2 )) && break; sleep 1
  done
  for i in $(seq 1 180); do sleep 2; ssh_t 'true' >/dev/null 2>&1 && break; done
  ssh_t 'cat /data/wdt-probe.record; /data/wdt-probe info' > "$rd/after-reset.txt" 2>&1 || true
fi

kill "$lpid" 2>/dev/null || true
pkill -f "$rd/qmp.sock" 2>/dev/null || true   # the QEMU process for this run
kill "$qpid" 2>/dev/null || true
for i in $(seq 1 20); do pgrep -f "$rd/qmp.sock" >/dev/null || break; sleep 0.5; done
rm -f "$rd/disk.raw"
echo "$id done"
