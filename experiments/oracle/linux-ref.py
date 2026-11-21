#!/usr/bin/env python3
"""Independent reference for qdrv-oracle: Linux's in-tree i6300esb driver on the same
QEMU device. Boots the Alpine Linux virt live ISO, loads the driver, runs busybox's
watchdog daemon, kills it without the magic close, and records QEMU's trace and events
for the oracle. If the Linux driver is accepted under oracle/specs/i6300esb.toml, the
spec is not tailored to our own driver.

    linux-ref.py <alpine-virt.iso> <run-id> [--timeout-s 4] [--kicks 8]
"""
import json
import os
import socket
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


class Serial:
    def __init__(self, path):
        for _ in range(100):
            try:
                self.s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                self.s.connect(path)
                break
            except OSError:
                time.sleep(0.2)
        self.s.settimeout(0.5)
        self.buf = b""
        self.log = open(path + ".log", "wb")

    def read_until(self, token, timeout):
        end = time.time() + timeout
        while time.time() < end:
            if token.encode() in self.buf:
                i = self.buf.index(token.encode()) + len(token)
                out, self.buf = self.buf[:i], self.buf[i:]
                return out.decode(errors="replace")
            try:
                chunk = self.s.recv(4096)
            except (socket.timeout, TimeoutError):
                continue
            if not chunk:
                break
            self.log.write(chunk); self.log.flush()
            self.buf += chunk
        raise TimeoutError(f"waiting for {token!r}; tail: {self.buf[-300:]!r}")

    def send(self, line):
        self.s.sendall(line.encode() + b"\r")


def main() -> int:
    iso, rid = sys.argv[1], sys.argv[2]
    tmo = int(sys.argv[sys.argv.index("--timeout-s") + 1]) if "--timeout-s" in sys.argv else 4
    kicks = int(sys.argv[sys.argv.index("--kicks") + 1]) if "--kicks" in sys.argv else 8
    rd = os.path.join(HERE, "run", "oracle1", rid)
    os.makedirs(rd, exist_ok=True)
    ser_path, qmp_path = os.path.join(rd, "ser.sock"), os.path.join(rd, "qmp.sock")
    for p in (ser_path, qmp_path):
        if os.path.exists(p):
            os.unlink(p)
    qemu = subprocess.Popen([
        "qemu-system-x86_64", "-machine", "pc", "-cpu", "IvyBridge", "-m", "512M", "-smp", "1",
        "-cdrom", iso, "-boot", "d", "-device", "i6300esb", "-action", "watchdog=pause",
        "-icount", "shift=0,sleep=off", "-display", "none", "-no-reboot",
        "-serial", f"unix:{ser_path},server,nowait", "-qmp", f"unix:{qmp_path},server,nowait",
        "-trace", "pci_cfg_write", "-trace", "memory_region_ops_write", "-D", os.path.join(rd, "qemu-trace.log"),
    ], stdout=open(os.path.join(rd, "qemu-stdout.txt"), "w"), stderr=subprocess.STDOUT)
    time.sleep(1)
    logger = subprocess.Popen([sys.executable, os.path.join(HERE, "experiments/e1/qmp_log.py"), qmp_path,
                               os.path.join(rd, "qmp-events.jsonl"), "--timeout", "900"])
    ser = Serial(ser_path)
    try:
        ser.read_until("login:", 600)
        ser.send("root")
        ser.read_until("# ", 120)
        script = (
            "modprobe i6300esb; sleep 1; ls -l /dev/watchdog; "
            f"echo 'wdt-exercise: armed timeout={tmo * 1000} kicks={kicks}' > /dev/ttyS0; "
            f"watchdog -T {tmo} -t 1 -F /dev/watchdog & WD=$!; "
            f"for i in $(seq 1 {kicks}); do sleep 1; echo \"wdt-exercise: kick $i\" > /dev/ttyS0; done; "
            "kill -9 $WD; echo 'wdt-exercise: stopped' > /dev/ttyS0; "
            "t0=$(cut -d' ' -f1 /proc/uptime | tr -d .); "
            "while true; do usleep 100000; t=$(cut -d' ' -f1 /proc/uptime | tr -d .); "
            "echo \"wdt-exercise: tick +$(( (t - t0) * 10 ))\" > /dev/ttyS0; done"
        )
        ser.send(script)
        # wait for the watchdog to act (QEMU pauses the guest)
        evp = os.path.join(rd, "qmp-events.jsonl")
        for _ in range(600):
            if os.path.exists(evp) and '"WATCHDOG"' in open(evp).read():
                break
            try:
                ser.read_until("\n", 1)
            except TimeoutError:
                pass
        time.sleep(1)
    finally:
        try:
            while True:
                ser.read_until("\n", 1)
        except Exception:
            pass
        logger.terminate()
        qemu.terminate()
        qemu.wait(10)
    os.replace(ser_path + ".log", os.path.join(rd, "serial.log"))
    out = subprocess.run([sys.executable, os.path.join(HERE, "oracle", "qdrv_oracle.py"), "check",
                          "--spec", os.path.join(HERE, "oracle", "specs", "i6300esb.toml"),
                          "--trace", os.path.join(rd, "qemu-trace.log"), "--serial", os.path.join(rd, "serial.log"),
                          "--qmp", os.path.join(rd, "qmp-events.jsonl"), "--json"], capture_output=True, text=True)
    open(os.path.join(rd, "verdict.json"), "w").write(out.stdout)
    print(out.stdout)
    return 0


if __name__ == "__main__":
    sys.exit(main())
