#!/usr/bin/env bash
# Build the Kickgate QNX 8.0 x86_64 QEMU image: compile, then mkqnximage with slm and the
# image/snippets overlay. Output: run/image-kg/output/disk-qemu (never committed).
#   tools/build-image.sh [secure] [extra mkqnximage options...]
# procnto gets -P ${KG_NONROOT_MAX_PRIO:-30}: no unprivileged process may run above priority 30,
# so none can take the CPU from kickgated (40) or qwdtd (50).
set -euo pipefail
# "secure": enforce image/secpol/kickgate.secpol (QNX security policy, secure mode)
if [[ "${1:-}" == secure ]]; then shift; set -- --secpol=secure --policy=/work/image/secpol/kickgate.secpol "$@"; fi
here="$(cd "$(dirname "$0")/.." && pwd)"
work="$here/run/image-kg"
mkdir -p "$work/local/snippets" "$here/run/ssh"
[[ -f "$here/run/ssh/id_ed25519" ]] || ssh-keygen -q -t ed25519 -N '' -C kickgate-lab -f "$here/run/ssh/id_ed25519"
cp "$here"/image/snippets/*.custom "$work/local/snippets/"
"$here/tools/sdp-shell.sh" make
"$here/tools/sdp-shell.sh" bash -c "cd /work/run/image-kg && mkdir -p output/option_files && \
  echo 'PROC_OPTIONS=\"-P ${KG_NONROOT_MAX_PRIO:-30}\"' > output/option_files/options.kickgate && \
  mkqnximage --type=qemu --arch=x86_64 --noprompt --force \
  --cpu=1 --ram=2G --hostname=kickgate --ip=dhcp --slm=yes --ssh-ident=/work/run/ssh/id_ed25519.pub --secpol=no --policy=none $* >/dev/null && \
  mkqnximage --build >/dev/null && ls -la output/disk-qemu"
