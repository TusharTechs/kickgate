#!/usr/bin/env python3
"""Log QEMU QMP events (JSON lines) until the socket closes or a stop condition is met.

    qmp_log.py <qmp.sock> <out.jsonl> [--stop-on WATCHDOG|RESET|...] [--timeout SEC]

Each line: {"host_time": <float>, "event": <name>, "data": {...}}. With --stop-on the
logger exits after the named event has been seen (status remains as QEMU left it).
"""
import json
import socket
import sys
import time


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__, file=sys.stderr)
        return 2
    sock_path, out_path = sys.argv[1], sys.argv[2]
    stop_on = None
    timeout = 3600.0
    args = sys.argv[3:]
    while args:
        a = args.pop(0)
        if a == "--stop-on":
            stop_on = args.pop(0)
        elif a == "--timeout":
            timeout = float(args.pop(0))

    deadline = time.time() + 30
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    while True:
        try:
            s.connect(sock_path)
            break
        except OSError:
            if time.time() > deadline:
                print("qmp_log: cannot connect", file=sys.stderr)
                return 1
            time.sleep(0.2)
    f = s.makefile("rw")
    f.readline()  # greeting
    f.write(json.dumps({"execute": "qmp_capabilities"}) + "\n")
    f.flush()
    end = time.time() + timeout
    with open(out_path, "a") as out:
        s.settimeout(1.0)
        while time.time() < end:
            try:
                line = f.readline()
            except (socket.timeout, TimeoutError):
                continue
            if not line:
                break
            msg = json.loads(line)
            if "event" not in msg:
                continue
            rec = {"host_time": time.time(), "event": msg["event"], "data": msg.get("data", {})}
            out.write(json.dumps(rec) + "\n")
            out.flush()
            if stop_on and msg["event"] == stop_on:
                return 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
