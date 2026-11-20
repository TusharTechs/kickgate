#!/usr/bin/env python3
"""Log QEMU QMP events (JSON lines) until the socket closes, a stop event, or a timeout.

    qmp_log.py <qmp.sock> <out.jsonl> [--stop-on WATCHDOG|RESET|...] [--timeout SEC]

Each line: {"host_time": <float>, "event": <name>, "data": {...}}.
"""
import json
import select
import socket
import sys
import time


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__, file=sys.stderr)
        return 2
    sock_path, out_path = sys.argv[1], sys.argv[2]
    stop_on, timeout = None, 3600.0
    args = sys.argv[3:]
    while args:
        a = args.pop(0)
        if a == "--stop-on":
            stop_on = args.pop(0)
        elif a == "--timeout":
            timeout = float(args.pop(0))

    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    deadline = time.time() + 30
    while True:
        try:
            s.connect(sock_path)
            break
        except OSError:
            if time.time() > deadline:
                print("qmp_log: cannot connect", file=sys.stderr)
                return 1
            time.sleep(0.2)

    buf = b""
    sent_caps = False
    end = time.time() + timeout
    with open(out_path, "a") as out:
        while time.time() < end:
            r, _, _ = select.select([s], [], [], 1.0)
            if not r:
                continue
            chunk = s.recv(65536)
            if not chunk:
                break
            buf += chunk
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                line = line.strip()
                if not line:
                    continue
                msg = json.loads(line)
                if "QMP" in msg and not sent_caps:
                    s.sendall(b'{"execute":"qmp_capabilities"}\n')
                    sent_caps = True
                    continue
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
