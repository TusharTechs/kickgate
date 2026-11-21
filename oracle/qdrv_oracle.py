#!/usr/bin/env python3
"""qdrv-oracle — judge a QNX driver for a QEMU-emulated device from the outside.

The oracle never runs or reads the driver's code. It reconstructs what the driver did to
the device from QEMU's own trace (every PCI configuration cycle with its width, every BAR
access) and checks it against a declarative device spec; it then checks what the device
did in response from QEMU's watchdog events and the guest's tick log.

    qdrv_oracle.py check --spec oracle/specs/i6300esb.toml --trace run/x/qemu-trace.log[.gz]
                         [--serial run/x/serial.log --qmp run/x/qmp-events.jsonl]
                         [--scenario kickstop|adopt] [--json]

Exit status 0 = accepted, 1 = rejected. Stdlib only (Python 3.11+).
"""
import argparse
import gzip
import json
import re
import sys
import tomllib

CF8 = 0xCF8
CFC = 0xCFC

MMIO = re.compile(r"memory_region_ops_write\s+cpu\s+\d+\s+mr\s+\S+\s+addr\s+0x(?P<addr>[0-9a-f]+)\s+value\s+0x(?P<val>[0-9a-f]+)\s+size\s+(?P<size>\d+)\s+name\s+'(?P<name>[^']*)'", re.I)
MMIO_R = re.compile(r"memory_region_ops_read\s+cpu\s+\d+\s+mr\s+\S+\s+addr\s+0x(?P<addr>[0-9a-f]+)\s+value\s+0x(?P<val>[0-9a-f]+)\s+size\s+(?P<size>\d+)\s+name\s+'(?P<name>[^']*)'", re.I)
MARK = re.compile(r"wdt-exercise: (?P<what>phase|kick|stopped|tick|armed|adopt)\b(?P<rest>.*)")


def load_events(trace_path, dev_name):
    """Return a time-ordered list of device events:
       ('cfg', offset, width, value) for configuration writes to the device,
       ('bar', offset, width, value) for BAR0 writes,
       ('bar_base', base) once the BAR base is learned."""
    events = []
    cf8_value = None
    bar_base = None
    opener = gzip.open if str(trace_path).endswith(".gz") else open
    with opener(trace_path, "rt", errors="replace") as fh:
        for line in fh:
            m = MMIO.search(line)
            if not m:
                continue
            addr, val, size, name = int(m["addr"], 16), int(m["val"], 16), int(m["size"]), m["name"]
            if name == "pci-conf-idx" or addr == CF8:
                cf8_value = val if (val & 0x80000000) else None
                continue
            if name == "pci-conf-data" or CFC <= addr < CFC + 4:
                if cf8_value is None:
                    continue
                bus, dev, fn = (cf8_value >> 16) & 0xFF, (cf8_value >> 11) & 0x1F, (cf8_value >> 8) & 0x7
                offset = (cf8_value & 0xFC) + (addr - CFC if addr >= CFC else 0)
                events.append(("cfgcycle", (bus, dev, fn), offset, size, val))
                continue
            if name == dev_name:
                # QEMU traces BAR accesses with absolute addresses in some versions and
                # offsets in others; normalise to offsets
                if bar_base is None and addr >= 0x1000:
                    bar_base = addr & ~0xF
                off = addr - bar_base if (bar_base is not None and addr >= bar_base) else addr
                events.append(("bar", off, size, val))
    return events, bar_base


def device_bdf(events, spec):
    """The device's bus/dev/fn: the one whose configuration offsets 0x60/0x68 are written
    (the watchdog has no other device-specific registers in that range)."""
    cands = {}
    for e in events:
        if e[0] == "cfgcycle" and e[2] in (spec["config"]["config_reg"]["offset"], spec["config"]["lock_reg"]["offset"]):
            cands[e[1]] = cands.get(e[1], 0) + 1
    return max(cands, key=cands.get) if cands else None


def check_protocol(events, spec, scenario, marks):
    cfg = spec["config"]
    b0 = spec["bar0"]
    R = {}
    viol = []

    def v(rule, msg):
        viol.append({"rule": rule, "detail": msg})

    bdf = device_bdf(events, spec)
    dev_events = []
    for e in events:
        if e[0] == "cfgcycle":
            if e[1] == bdf:
                dev_events.append(("cfg", e[2], e[3], e[4]))
        else:
            dev_events.append(e)

    unlock = b0["unlock"]
    reload_off, t1_off, t2_off = b0["reload"]["offset"], b0["timer1"]["offset"], b0["timer2"]["offset"]
    defined = {reload_off: b0["reload"]["width"], t1_off: b0["timer1"]["width"], t2_off: b0["timer2"]["width"]}
    bar_writes = [e for e in dev_events if e[0] == "bar"]
    seq = []  # recent bar writes to the reload register for unlock tracking
    preloaded = {t1_off: False, t2_off: False}
    last_preload = {t1_off: None, t2_off: None}
    clears_this_enable = 0
    reported_clears = False
    enabled = False
    enable_transitions = 0
    kicks = 0
    for e in dev_events:
        if e[0] == "cfg":
            _, off, width, val = e
            if off == cfg["config_reg"]["offset"]:
                if width != cfg["config_reg"]["width"]:
                    v("P2", f"config 0x{off:x} written with width {width} (device latches only {cfg['config_reg']['width']}): write has no effect")
                if val & cfg["freq_bit"]:
                    v("P6", "1 MHz clock scale selected")
                if val & cfg["reboot_disable_bit"]:
                    v("P6", "reboot on expiry disabled")
            elif off == cfg["lock_reg"]["offset"]:
                if width != cfg["lock_reg"]["width"]:
                    v("P2", f"lock register written with width {width} (device latches only {cfg['lock_reg']['width']}): write has no effect")
                    continue
                if val & cfg["lock_bit"]:
                    v("P4", "lock bit set: the timer can no longer be stopped")
                now_en = bool(val & cfg["enable_bit"])
                if now_en and not enabled:
                    enable_transitions += 1
                    clears_this_enable = 0
                    # preload registers keep their values across disable; they must have
                    # been written at least once before the first enable
                    if not (preloaded[t1_off] and preloaded[t2_off]):
                        v("P5", "watchdog enabled before both timers were preloaded")
                enabled = now_en
            continue
        _, off, width, val = e
        if off not in defined:
            v("P7", f"write to undefined BAR0 offset 0x{off:x}")
            continue
        if off == reload_off and val in unlock:
            seq.append(val)
            seq = seq[-2:]
            if width != defined[off]:
                pass  # the device accepts the unlock bytes at any width
            continue
        unlocked = seq == unlock
        seq = []
        if width != defined[off]:
            v("P2", f"write to 0x{off:x} with width {width} (register is {defined[off]} bytes): ignored by the device")
        if not unlocked:
            v("P1", f"write 0x{val:x} to 0x{off:x} without the unlock sequence")
        if off == reload_off:
            known = b0["kick_value"] | b0["clear_flag_value"]
            if val & ~known:
                v("P3", f"reload register written with 0x{val:x} (undefined bits)")
            if val & b0["kick_value"]:
                kicks += 1
            if val & b0["clear_flag_value"]:
                clears_this_enable += 1
                if clears_this_enable > 1 and not reported_clears:
                    v("P3", "previous-reboot flag cleared repeatedly within one enable period: erases the evidence of a watchdog reset")
                    reported_clears = True
        else:
            preloaded[off] = True
            if unlocked and width == defined[off]:
                last_preload[off] = val & 0xFFFFF
    R["kicks_observed"] = kicks
    if last_preload[t1_off] is not None and last_preload[t2_off] is not None:
        R["programmed_timeout_ms"] = (last_preload[t1_off] + last_preload[t2_off]) * spec["device"]["stage_tick_ns"] / 1e6
    R["enable_transitions"] = enable_transitions
    R["bar_writes"] = len(bar_writes)
    R["device"] = None if bdf is None else "%02x:%02x.%x" % bdf

    if scenario == "adopt":
        # P8: after phase 1's last kick the restarted driver must neither disable nor re-preload
        n1, seen, p2 = marks.get("phase1_kicks", 0), 0, None
        for i, e in enumerate(dev_events):
            if e[0] == "bar" and e[1] == reload_off and (e[3] & b0["kick_value"]):
                seen += 1
                if seen == n1:
                    p2 = i + 1
                    break
        if n1 and p2 is None:
            v("P8", f"phase 1 kicks not found in the trace ({seen} of {n1})")
        if p2 is not None:
            for e in dev_events[p2:]:
                if e[0] == "cfg" and e[1] == cfg["lock_reg"]["offset"] and e[2] == cfg["lock_reg"]["width"] and not (e[3] & cfg["enable_bit"]):
                    v("P8", "restarted driver disabled the running watchdog"); break
                if e[0] == "bar" and e[1] in (t1_off, t2_off):
                    v("P8", "restarted driver reprogrammed the running watchdog"); break
    return R, viol


def check_behaviour(serial, qmp_events, timeout_ms):
    R, viol = {}, []
    wd = [e for e in qmp_events if e.get("event") == "WATCHDOG"]
    R["watchdog_events"] = len(wd)
    stopped = re.search(r"wdt-exercise: stopped", serial) is not None
    ticks = [int(t) for t in re.findall(r"wdt-exercise: tick \+(\d+)", serial)]
    kicks = re.findall(r"wdt-exercise: kick (\d+)", serial)
    planned = re.search(r"wdt-exercise: armed .*kicks=(\d+)", serial)
    if planned and len(kicks) < int(planned.group(1)):
        viol.append({"rule": "B1", "detail": f"watchdog acted while kicking (after {len(kicks)} of {planned.group(1)} kicks)"})
    if not stopped:
        R["expiry_bracket_ms"] = None
        return R, viol
    if len(wd) != 1:
        viol.append({"rule": "B2", "detail": f"{len(wd)} watchdog events after kicks stopped (expected 1)"})
    last = ticks[-1] if ticks else 0
    bracket = [last, last + 110]
    R["expiry_bracket_ms"] = bracket
    if len(wd) == 1 and timeout_ms:
        if bracket[1] < timeout_ms or bracket[0] > 1.5 * timeout_ms:
            viol.append({"rule": "B2", "detail": f"expiry {bracket} ms after the last kick, outside {timeout_ms:.0f}-{1.5 * timeout_ms:.0f} ms"})
    return R, viol


def judge(spec_path, trace_path, serial_path=None, qmp_path=None, scenario="kickstop", timeout_ms=0.0):
    """Judge one recorded run. Returns the verdict dict (accepted, protocol, behaviour, violations)."""
    spec = tomllib.load(open(spec_path, "rb"))
    events, bar_base = load_events(trace_path, spec["device"]["name"])
    serial = open(serial_path, errors="replace").read() if serial_path else ""
    marks = {}
    if scenario == "adopt":
        # Phase 1 arms the watchdog, kicks N times and exits without any further write.
        # Every device write after its N-th kick therefore belongs to the restarted driver.
        m = re.search(r"phase1_kicks=(\d+)", serial)
        marks["phase1_kicks"] = int(m.group(1)) if m else 0
    pr, pv = check_protocol(events, spec, scenario, marks)
    qmp = []
    if qmp_path:
        with open(qmp_path) as fh:
            qmp = [json.loads(l) for l in fh if l.strip()]
    timeout = timeout_ms or pr.get("programmed_timeout_ms", 0.0)
    br, bv = check_behaviour(serial, qmp, timeout) if serial_path else ({}, [])
    br["timeout_ms_used"] = timeout
    return {"accepted": not pv and not bv, "protocol": pr, "behaviour": br,
            "violations": pv + bv, "bar0_base": hex(bar_base) if bar_base else None}


def rules(spec_path):
    """The rule texts of a spec: the comment block under [rules], keyed by rule id."""
    out, cur = {}, None
    in_rules = False
    for line in open(spec_path):
        if line.startswith("["):
            in_rules = line.strip() == "[rules]"
            continue
        if not in_rules or not line.startswith("#"):
            continue
        m = re.match(r"#\s+([PB]\d+)\s+(.*)", line)
        if m:
            cur = m.group(1)
            out[cur] = m.group(2).strip()
        elif cur:
            out[cur] += " " + line.lstrip("#").strip()
    return out


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=["check"])
    ap.add_argument("--spec", required=True)
    ap.add_argument("--trace", required=True)
    ap.add_argument("--serial")
    ap.add_argument("--qmp")
    ap.add_argument("--scenario", default="kickstop", choices=["kickstop", "adopt"])
    ap.add_argument("--timeout-ms", type=float, default=0.0, help="programmed two-stage timeout")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()
    verdict = judge(a.spec, a.trace, a.serial, a.qmp, a.scenario, a.timeout_ms)
    pr = verdict["protocol"]
    if a.json:
        print(json.dumps(verdict, indent=1))
    else:
        print(("ACCEPTED" if verdict["accepted"] else "REJECTED") + f"  kicks={pr.get('kicks_observed')} device={pr.get('device')}")
        for x in verdict["violations"]:
            print(f"  {x['rule']}: {x['detail']}")
    return 0 if verdict["accepted"] else 1


if __name__ == "__main__":
    sys.exit(main())
