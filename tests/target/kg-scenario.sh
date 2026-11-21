#!/bin/sh
# Guest-side campaign scenario (runs on the QNX target, once per run).
#   kg-scenario.sh <arm> <fault> <seed>       configure, inject, observe
#   kg-scenario.sh post                        observation after a hardware reset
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

if [ "$1" = post ]; then
  say "post start"
  sleep 20
  observe_tail
  say "done"
  exit 0
fi

arm=$1; fault=$2; seed=$3
say "start arm=$arm fault=$fault seed=$seed"
rm -f /data/kickgate/cause.json /data/kickgate/last-cause.json /data/kickgate/fault-* /dev/shmem/kg-fault-* 2>/dev/null
case $arm in
  A)  slmctl "stop kickgated" >/dev/null; nohup hbkick -t 6000 -P 500 -p 10 >/dev/null 2>&1 & ;;
  B)  : ;;
  C1) slmctl "stop kickgated" >/dev/null; nohup kickgated -c /system/etc/kickgate.conf -m heartbeat -p 40 >/dev/null 2>&1 & ;;
  C2) slmctl "stop kickgated" >/dev/null; nohup kickgated -c /system/etc/kickgate.conf -p 9 >/dev/null 2>&1 & ;;
esac
sleep $SETTLE
sleep $(( (seed * 7919) % 20 ))
say "inject $fault"
case $fault in
  H)  : ;;
  F1) kill -SEGV $(uplink_pid) ;;
  F2) kill -USR1 $(uplink_pid) ;;
  F3) nohup kgctl hog 20 30 >/dev/null 2>&1 & ;;
  F4) slay -9 -f qwdtd ;;
  F5) kill -USR2 $(uplink_pid) ;;
esac
sleep $((OBSERVE - 6))
observe_tail
say "done"
