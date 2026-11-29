#!/usr/bin/env bash
# One campaign run: fresh image, boot, run the guest scenario, follow it through a
# hardware reset if one happens, collect evidence.
#   experiments/campaign/run-one.sh <campaign> <arm> <fault> <seed> <ssh-port>
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
camp=$1 arm=$2 fault=$3 seed=$4 port=$5
id="$camp-$arm-$fault-s$seed"
rd="$here/run/$camp/$id"
rm -rf "$rd"; mkdir -p "$rd"
img="$here/run/image-kg/output/disk-qemu"
[[ $arm == S ]] && img="$here/run/image-secure/disk-qemu"     # campaign 3: security policy enforced
cp "$img" "$rd/disk.raw"
export SSH_PORT=$port WEB_PORT=$((port + 6000)) MACHINE=pc ICOUNT=1 WDT_ACTION=reset TRACE=0
"$here/scripts/run-qemu.sh" "$rd/disk.raw" "$camp/$id" > "$rd/qemu-stdout.txt" 2>&1 &
ssh_t() { SSH_PORT=$port "$here/scripts/tssh.sh" "$@"; }
boots() { grep -c "Startup complete" "$rd/serial.log" 2>/dev/null || true; }
wait_ssh() { for i in $(seq 1 150); do ssh_t true >/dev/null 2>&1 && return 0; sleep 2; done; return 1; }

wait_ssh || { echo "$id: no ssh" > "$rd/error.txt"; }
sleep 3
ssh_t --put "$here/tests/target/kg-scenario.sh" /data/kg-scenario.sh >/dev/null
# campaign1 ran the observer at the shell's priority; later campaigns run it at 30, above
# the hog (20) and below the supervisors (40), so it can sample work during the fault
launch=""; [[ $camp != campaign1 ]] && launch="on -p 30"
[[ $camp == campaign3 || $camp == campaign3b || $camp == campaign4 || $camp == pilot3 || $camp == pilot4 ]] && launch="on -p 29"     # below the kernel's -P 30 cap for unprivileged processes
# launch the scenario; if its first line does not reach the serial console within 30 s,
# launch it again, and record each retry in harness.txt
for try in 1 2 3; do
  ssh_t "chmod +x /data/kg-scenario.sh; nohup $launch /data/kg-scenario.sh $arm $fault $seed $camp >/dev/null 2>&1 &" >/dev/null 2>&1
  for i in $(seq 1 30); do grep -q "kg-scenario: start" "$rd/serial.log" 2>/dev/null && break 2; sleep 1; done
  echo "$id: scenario launch $try not seen, retrying" >> "$rd/harness.txt"
done

result=timeout
for i in $(seq 1 900); do
  if grep -q "kg-scenario: done" "$rd/serial.log" 2>/dev/null; then result=done; break; fi
  b=$(boots); if (( ${b:-0} >= 2 )); then result=reset; break; fi
  sleep 1
done
if [[ $result == reset ]]; then
  # stay with the guest through further resets until the post-reset observation completes
  for attempt in 1 2 3 4 5; do       # campaign 4 F11 goes through three resets
    wait_ssh || break
    sleep 3
    ssh_t "nohup $launch /data/kg-scenario.sh post $arm $camp >/dev/null 2>&1 &" >/dev/null 2>&1
    for i in $(seq 1 300); do
      grep -q "kg-scenario: done" "$rd/serial.log" 2>/dev/null && break 2
      sleep 1
    done
  done
fi
ssh_t 'cat /data/kickgate/history.jsonl' > "$rd/history.jsonl" 2>/dev/null || true
echo "{\"campaign\":\"$camp\",\"arm\":\"$arm\",\"fault\":\"$fault\",\"seed\":$seed,\"end\":\"$result\"}" > "$rd/run.json"
pkill -f "$camp/$id/qmp.sock" 2>/dev/null || true
sleep 1
rm -f "$rd/disk.raw"
echo "$id $result boots=$(boots)"
