#!/usr/bin/env bash
# Boot a QNX 8.0 x86_64 image in QEMU (TCG, deterministic virtual time) with an
# emulated Intel 6300ESB watchdog, QMP, serial log and PCI/MMIO tracing.
#   scripts/run-qemu.sh <disk-image> [run-id]
# Environment:
#   MACHINE=q35|q35-bridge|pc   (default q35-bridge)
#   WDT_ACTION=pause|reset|none (default pause)
#   TRACE=1                     enable pci_cfg_* / memory_region_ops_* tracing
#   SSH_PORT=2222               host port forwarded to guest :22
set -euo pipefail
disk="${1:?usage: run-qemu.sh <disk-image> [run-id]}"
run_id="${2:-$(date +%Y%m%d-%H%M%S)}"
here="$(cd "$(dirname "$0")/.." && pwd)"
out="$here/run/$run_id"; mkdir -p "$out"

MACHINE="${MACHINE:-q35-bridge}"
WDT_ACTION="${WDT_ACTION:-pause}"
SSH_PORT="${SSH_PORT:-2222}"

args=(-cpu IvyBridge -m 2G -smp 1 -icount shift=0,sleep=off
      -drive "file=$disk,format=raw,if=virtio"
      -netdev "user,id=n0,hostfwd=tcp::${SSH_PORT}-:22" -device virtio-net-pci,netdev=n0
      -qmp "unix:$out/qmp.sock,server,nowait"
      -serial "file:$out/serial.log" -display none)
[[ "$WDT_ACTION" != reset ]] && args+=(-no-reboot)
case "$MACHINE" in
  q35)        args+=(-machine q35 -device i6300esb) ;;
  q35-bridge) args+=(-machine q35 -device pcie-pci-bridge,id=br0 -device i6300esb,bus=br0) ;;
  pc)         args+=(-machine pc -device i6300esb) ;;
  *) echo "unknown MACHINE=$MACHINE" >&2; exit 2 ;;
esac
[[ "$WDT_ACTION" != none ]] && args+=(-action "watchdog=$WDT_ACTION")
if [[ "${TRACE:-0}" == 1 ]]; then
  args+=(-trace 'pci_cfg_*' -trace 'memory_region_ops_*' -D "$out/qemu-trace.log")
fi

{
  echo "{\"run_id\":\"$run_id\",\"machine\":\"$MACHINE\",\"watchdog_action\":\"$WDT_ACTION\","
  echo " \"qemu\":\"$(qemu-system-x86_64 --version | head -1)\",\"host\":\"$(sysctl -n machdep.cpu.brand_string 2>/dev/null || uname -m)\","
  echo " \"git\":\"$(git -C "$here" rev-parse --short HEAD 2>/dev/null || echo none)\",\"args\":\"${args[*]}\"}"
} > "$out/manifest.json"

echo "run dir: $out  (ssh: ssh -p $SSH_PORT root@localhost)"
exec qemu-system-x86_64 "${args[@]}"
