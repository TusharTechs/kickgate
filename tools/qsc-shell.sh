#!/usr/bin/env bash
# Run the QNX Software Center (Linux host build) inside the x86_64 container.
# Everything it installs stays on this machine, in the developer's own folders:
#   ~/qnx     QNX Software Center
#   ~/qnx800  QNX SDP 8.0
#   ~/.qnx    licence and user configuration
#
#   tools/qsc-shell.sh install <extracted-installer-dir>   # run the installer (you accept the EULA)
#   tools/qsc-shell.sh clt [args...]                        # qnxsoftwarecenter_clt
#   tools/qsc-shell.sh                                      # shell with the same mounts
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE="kickgate-sdp:24.04"
mkdir -p "$HOME/qnx" "$HOME/qnx800" "$HOME/.qnx"

if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
  docker build --platform linux/amd64 -t "$IMAGE" \
    --build-arg USER_ID="$(id -u)" --build-arg GROUP_ID="$(id -g)" "$here/tools/docker"
fi

mounts=(-v "$HOME/qnx:/home/dev/qnx" -v "$HOME/qnx800:/home/dev/qnx800" -v "$HOME/.qnx:/home/dev/.qnx")
tty_flags=(-i); [[ -t 0 ]] && tty_flags=(-it)

case "${1:-}" in
  install)
    src="${2:?usage: qsc-shell.sh install <extracted-installer-dir>}"
    src="$(cd "$src" && pwd)"
    exec docker run --rm "${tty_flags[@]}" --platform linux/amd64 "${mounts[@]}" -v "$src:/stage" "$IMAGE" \
      bash -c 'cd /stage && bash start.sh --disable-auto-start --target /home/dev/qnx'
    ;;
  clt)
    shift
    exec docker run --rm "${tty_flags[@]}" --platform linux/amd64 "${mounts[@]}" "$IMAGE" \
      /home/dev/qnx/qnxsoftwarecenter/qnxsoftwarecenter_clt "$@"
    ;;
  *)
    exec docker run --rm "${tty_flags[@]}" --platform linux/amd64 "${mounts[@]}" "$IMAGE" bash
    ;;
esac
