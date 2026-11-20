#!/usr/bin/env bash
# Open (or run a command in) an x86_64 Linux container with the QNX SDP 8.0 host tools.
# The SDP stays on the host at $QNX_SDP (default ~/qnx800) and is mounted read-only.
#   tools/sdp-shell.sh                 # interactive shell, SDP environment sourced
#   tools/sdp-shell.sh make -C src     # run one command
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
QNX_SDP="${QNX_SDP:-$HOME/qnx800}"
QNX_CFG="${QNX_CFG:-$HOME/.qnx}"
IMAGE="kickgate-sdp:24.04"

[[ -f "$QNX_SDP/qnxsdp-env.sh" ]] || { echo "QNX SDP not found at $QNX_SDP (set QNX_SDP)" >&2; exit 1; }
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
  docker build --platform linux/amd64 -t "$IMAGE" \
    --build-arg USER_ID="$(id -u)" --build-arg GROUP_ID="$(id -g)" "$here/tools/docker"
fi

tty_flags=(-i); [[ -t 0 ]] && tty_flags=(-it)
mounts=(-v "$QNX_SDP:/home/dev/qnx800:ro" -v "$here:/work")
[[ -d "$QNX_CFG" ]] && mounts+=(-v "$QNX_CFG:/home/dev/.qnx")

if (( $# == 0 )); then
  exec docker run --rm "${tty_flags[@]}" --platform linux/amd64 "${mounts[@]}" "$IMAGE" \
    bash -c 'source /home/dev/qnx800/qnxsdp-env.sh && exec bash'
else
  exec docker run --rm "${tty_flags[@]}" --platform linux/amd64 "${mounts[@]}" "$IMAGE" \
    bash -c 'source /home/dev/qnx800/qnxsdp-env.sh && exec "$@"' bash "$@"
fi
