#!/bin/sh
# Guest-side campaign scenario (runs on the QNX target, once per run).
#   kg-scenario.sh <arm> <fault> <seed> [campaign]   configure, inject, observe
#   kg-scenario.sh post [arm campaign]               observation after a hardware reset
# campaign1 keeps its original behaviour (whole-second offsets, no mid-fault sample, arm
# not re-applied after a reset). Later campaigns use millisecond offsets, sample work
# during the fault, and re-apply the arm after a reset.
# Reports on the serial console with lines prefixed "kg-scenario:". Guest time only.
SETTLE=15; OBSERVE=120
say() { echo "kg-scenario: $*" > /dev/ser1; }
uplink_pid() { slmctl "active -v" | awk '$1=="uplink"{print $NF}'; }
observe_tail() {
  w0=$(kgctl work); sleep 6; w1=$(kgctl work)
  say "work0 $w0"; say "work1 $w1"
  # after a reset kickgated moves the previous boot's cause to last-cause.json
  if [ -f /data/kickgate/cause.json ]; then say "cause $(cat /data/kickgate/cause.json)"
  elif [ -f /data/kickgate/last-cause.json ]; then say "cause $(cat /data/kickgate/last-cause.json)"
  else say "cause none"; fi
}

apply_arm() {
  case $1 in
    A)   slmctl "stop kickgated" >/dev/null; nohup hbkick -t 6000 -P 500 -p 10 >/dev/null 2>&1 & ;;
    A40) slmctl "stop kickgated" >/dev/null; nohup hbkick -t 6000 -P 500 -p 40 >/dev/null 2>&1 & ;;
    B|S) : ;;
    B0)  slmctl "stop kickgated" >/dev/null; nohup kickgated -c /system/etc/kickgate.conf -p 40 -s 0 >/dev/null 2>&1 & ;;
    C1)  slmctl "stop kickgated" >/dev/null; nohup kickgated -c /system/etc/kickgate.conf -m heartbeat -p 40 >/dev/null 2>&1 & ;;
    C2)  slmctl "stop kickgated" >/dev/null; nohup kickgated -c /system/etc/kickgate.conf -p 9 >/dev/null 2>&1 & ;;
  esac
}

if [ "$1" = post ]; then
  say "post start"
  if [ -n "$3" ] && [ "$3" != campaign1 ]; then say "post re-apply arm $2"; apply_arm "$2"; fi
  sleep 20
  observe_tail
  say "done"
  exit 0
fi

arm=$1; fault=$2; seed=$3; camp=${4:-campaign1}
say "start arm=$arm fault=$fault seed=$seed campaign=$camp"
rm -f /data/kickgate/cause.json /data/kickgate/last-cause.json /data/kickgate/fault-* /dev/shmem/kg-fault-* 2>/dev/null
apply_arm $arm
sleep $SETTLE
if [ "$camp" = campaign1 ]; then
  sleep $(( (seed * 7919) % 20 ))
else
  off=$(( (seed * 7919) % 20000 ))
  sleep $(( off / 1000 )).$(printf %03d $(( off % 1000 )))
fi
say "inject $fault"
case $fault in
  H)  : ;;
  F1) kill -SEGV $(uplink_pid) ;;
  F2) kill -USR1 $(uplink_pid) ;;
  F3) nohup kgctl hog 20 30 >/dev/null 2>&1 & ;;
  F4) slay -9 -f qwdtd ;;
  F5) kill -USR2 $(uplink_pid) ;;
  F3p) nohup kgctl hog 20 600 >/dev/null 2>&1 & ;;
  F6) kill -USR2 $(uplink_pid) $(slmctl "active -v" | awk '$1=="writer"{print $NF}') ;;
  F7) nohup logpack -p 20 -t 3 -s 30 >/dev/null 2>&1 & ;;
  F8) nohup confd -p 10 >/dev/null 2>&1 & sleep 1; nohup confq -p 20 -s 30 >/dev/null 2>&1 & ;;
  F9) on -u 1000:1000 nohup logpack -p 20 -r -s 600 >/dev/null 2>&1 & ;;
  F10) nohup logpack -p 25 -d 30 -s 600 >/dev/null 2>&1 & ;;
  F11) kgctl fault uplink livelock persistent >/dev/null; kill -USR1 $(uplink_pid) ;;
esac
if [ "$camp" = campaign1 ]; then
  sleep $((OBSERVE - 6))
else
  sleep 8; m0=$(kgctl work); sleep 6; m1=$(kgctl work)
  say "mid0 $m0"; say "mid1 $m1"
  sleep $((OBSERVE - 6 - 14))
fi
observe_tail
say "done"
