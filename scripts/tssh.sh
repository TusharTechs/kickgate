#!/usr/bin/env bash
# Run a command on the QEMU QNX target over the forwarded ssh port.
#   scripts/tssh.sh 'uname -a'          scripts/tssh.sh            (interactive)
#   scripts/tssh.sh --put local remote  (copy a file to the target)
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
port="${SSH_PORT:-2222}"
opts=(-i "$here/run/ssh/id_ed25519" -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null
      -o LogLevel=ERROR -o ConnectTimeout=20)
if [[ "${1:-}" == "--put" ]]; then
  exec scp -P "$port" "${opts[@]}" "$2" "root@localhost:$3"
fi
exec ssh -p "$port" "${opts[@]}" root@localhost "$@"
