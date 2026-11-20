#!/usr/bin/env bash
# Build the Kickgate QNX 8.0 x86_64 QEMU image: compile, then mkqnximage with slm and the
# image/snippets overlay. Output: run/image-kg/output/disk-qemu (never committed).
#   tools/build-image.sh [extra mkqnximage options...]
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
work="$here/run/image-kg"
mkdir -p "$work/local/snippets" "$here/run/ssh"
[[ -f "$here/run/ssh/id_ed25519" ]] || ssh-keygen -q -t ed25519 -N '' -C kickgate-lab -f "$here/run/ssh/id_ed25519"
cp "$here"/image/snippets/*.custom "$work/local/snippets/"
"$here/tools/sdp-shell.sh" make
"$here/tools/sdp-shell.sh" bash -c "cd /work/run/image-kg && mkqnximage --type=qemu --arch=x86_64 --noprompt --force \
  --cpu=1 --ram=2G --hostname=kickgate --ip=dhcp --slm=yes --ssh-ident=/work/run/ssh/id_ed25519.pub $* >/dev/null && \
  mkqnximage --build >/dev/null && ls -la output/disk-qemu"
