#!/usr/bin/env bash
# One oracle run: boot the plain image, run wdt-exercise (reference or mutant) in a
# scenario, then let qdrv-oracle judge from QEMU's trace and events only.
#   experiments/oracle/run-oracle.sh <variant> <scenario> <n> <ssh-port>
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
variant=$1 scenario=$2 n=$3 port=$4
id="oracle1-$variant-$scenario-$n"
rd="$here/run/oracle1/$id"
rm -rf "$rd"; mkdir -p "$rd"
cp "$here/run/image/output/disk-qemu" "$rd/disk.raw"
export SSH_PORT=$port MACHINE=pc ICOUNT=1 WDT_ACTION=pause TRACE=1
"$here/scripts/run-qemu.sh" "$rd/disk.raw" "oracle1/$id" > "$rd/qemu-stdout.txt" 2>&1 &
python3 "$here/experiments/e1/qmp_log.py" "$rd/qmp.sock" "$rd/qmp-events.jsonl" --timeout 900 &
lpid=$!
ssh_t() { SSH_PORT=$port "$here/scripts/tssh.sh" "$@"; }
for i in $(seq 1 150); do ssh_t true >/dev/null 2>&1 && break; sleep 2; done
ssh_t --put "$here/out/oracle/wdt-exercise-$variant" /data/wdt-exercise >/dev/null
ssh_t 'chmod +x /data/wdt-exercise'
case $scenario in
  kickstop) cmd="/data/wdt-exercise kickstop 4000 12 500" ;;
  adopt)    cmd="/data/wdt-exercise adopt1 4000 5 500 && /data/wdt-exercise adopt2 8 500" ;;
esac
( ssh_t "$cmd" > "$rd/exercise.txt" 2>&1 & echo $! > "$rd/ssh.pid" )
for i in $(seq 1 240); do
  grep -q '"WATCHDOG"' "$rd/qmp-events.jsonl" 2>/dev/null && break
  sleep 1
done
sleep 2
kill "$(cat "$rd/ssh.pid")" 2>/dev/null || true
kill "$lpid" 2>/dev/null || true
pkill -f "oracle1/$id/qmp.sock" 2>/dev/null || true
sleep 1
python3 "$here/oracle/qdrv_oracle.py" check --spec "$here/oracle/specs/i6300esb.toml" \
  --trace "$rd/qemu-trace.log" --serial "$rd/serial.log" --qmp "$rd/qmp-events.jsonl" \
  --scenario "$scenario" --timeout-ms 4000 --json > "$rd/verdict.json"
gzip -f "$rd/qemu-trace.log"
rm -f "$rd/disk.raw"
python3 -c "import json;v=json.load(open('$rd/verdict.json'));print('$id', 'ACCEPTED' if v['accepted'] else 'REJECTED', ';'.join(x['rule'] for x in v['violations']))"
