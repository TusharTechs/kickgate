#!/usr/bin/env bash
# One-time QNX SDP 8.0 setup through the QNX Software Center command-line tool,
# run inside the x86_64 container. The myQNX password and licence key are typed by
# the developer at prompts inside the container and are never written to shell
# history or to this repository.
#   tools/qsc-setup.sh [myqnx-email]
set -euo pipefail
user="${1:-}"
IMAGE="kickgate-sdp:24.04"
mkdir -p "$HOME/qnx" "$HOME/qnx800" "$HOME/.qnx"
mounts=(-v "$HOME/qnx:/home/dev/qnx" -v "$HOME/qnx800:/home/dev/qnx800" -v "$HOME/.qnx:/home/dev/.qnx")

exec docker run --rm -it --platform linux/amd64 "${mounts[@]}" -e MYQNX_USER="$user" "$IMAGE" bash -c '
set -uo pipefail
CLT=/home/dev/qnx/qnxsoftwarecenter/qnxsoftwarecenter_clt
[[ -n "$MYQNX_USER" ]] || read -rp "myQNX email: " MYQNX_USER
read -rsp "myQNX password (hidden): " MYQNX_PASS; echo
cred=(-myqnx.user "$MYQNX_USER" -myqnx.password "$MYQNX_PASS")
step() { echo; echo "=== $* ==="; }

step "1/5 licence keys"
"$CLT" "${cred[@]}" -syncLicenseKeys >/dev/null 2>&1 || true
if ! "$CLT" -listLicenseKeys 2>&1 | grep -qiE "activated|valid"; then
  echo "Enter the licence key shown in myQNX License Manager (format XXXX-XXXX-XXXX-XXXX-XXXX)."
  read -rsp "Licence key (hidden): " LKEY; echo
  "$CLT" "${cred[@]}" -addLicenseKey "$LKEY" || true
  "$CLT" "${cred[@]}" -activateLicenseKey "$LKEY" 2>/dev/null || true
  unset LKEY
fi
"$CLT" "${cred[@]}" -activateAll || true
"$CLT" -listLicenseKeys 2>&1 | sed -E "s/[A-Z0-9]{4}-[A-Z0-9]{4}-[A-Z0-9]{4}-[A-Z0-9]{4}-[A-Z0-9]{4}/<key>/g"

step "2/5 mirror SDP 8.0 metadata"
"$CLT" "${cred[@]}" -mirrorBaseline qnx800 || exit 2

step "3/5 install QNX SDP 8.0 baseline into ~/qnx800 (several GB; this takes a while)"
"$CLT" "${cred[@]}" -installBaseline com.qnx.qnx800 -destination /home/dev/qnx800 || exit 3

step "4/5 look for the QEMU quick start target image package"
"$CLT" "${cred[@]}" -listQuery qemu 2>&1 | tail -n 40

step "5/5 verify installation"
"$CLT" -destination /home/dev/qnx800 -verifyInstallation && echo "installation verified"
unset MYQNX_PASS cred
echo; echo "Done. You can close this tab."
'
