#!/usr/bin/env python3
"""Summarise E1 runs into results/e1.json against scenarios/e1/thresholds.toml.

    summarize.py <run-dir-root> <out.json>

All times are QEMU virtual time observed by the guest (CLOCK_MONOTONIC) and describe the
behaviour of the test program against the emulated device, not QNX performance.
"""
import glob
import json
import os
import re
import sys

TICK_RE = re.compile(r"wdt-probe: tick \+(\d+)ms")
KICK_T_RE = re.compile(r"wdt-probe: kick (\d+) t=(\d+)")
STOP_T_RE = re.compile(r"wdt-probe: kicks stopped t=(\d+)")
KICK_RE = re.compile(r"wdt-probe: kick (\d+) ")


def load_events(path):
    ev = []
    if os.path.exists(path):
        with open(path) as fh:
            for line in fh:
                line = line.strip()
                if line:
                    ev.append(json.loads(line))
    return ev


def pause_run(rd):
    params = json.load(open(os.path.join(rd, "params.json")))
    timeout_ms = (params["t1"] + params["t2"]) * (1 << 15) * 30 / 1e6
    serial = open(os.path.join(rd, "serial.log"), errors="replace").read()
    kicks = [int(k) for k in KICK_RE.findall(serial)]
    stopped = "kicks stopped" in serial
    ticks = [int(t) for t in TICK_RE.findall(serial)]
    events = [e["event"] for e in load_events(os.path.join(rd, "qmp-events.jsonl"))]
    wd = events.count("WATCHDOG")
    trace = {}
    tv = os.path.join(rd, "trace-verdict.json")
    if os.path.exists(tv):
        trace = json.load(open(tv))
    # Expiry is measured from the LAST KICK (thresholds.toml). Ticks are printed relative to
    # the "kicks stopped" line, which follows the record write, so add that offset.
    kick_ts = KICK_T_RE.findall(serial)
    stop_m = STOP_T_RE.search(serial)
    offset = (int(stop_m.group(1)) - int(kick_ts[-1][1])) if (stop_m and kick_ts) else 0
    last_tick = (ticks[-1] if ticks else 0) + offset
    upper = last_tick + 110  # the next tick (100 ms period) would have printed by then
    kick_period_ms = params["kick_ms"]
    periods_kicked = (max(kicks) * kick_period_ms / timeout_ms) if kicks else 0
    ok_while = stopped and wd >= 1 and max(kicks or [0]) >= 1 and periods_kicked >= 10
    ok_after = wd == 1 and stopped and upper >= timeout_ms and last_tick <= 1.5 * timeout_ms
    return {
        "run": os.path.basename(rd),
        "timeout_ms_configured": round(timeout_ms, 3),
        "kicks_delivered": max(kicks) if kicks else 0,
        "timeout_periods_kicked": round(periods_kicked, 2),
        "watchdog_events_total": wd,
        "watchdog_event_while_kicking": not stopped,
        "expiry_after_last_kick_ms_bracket": [last_tick, upper],
        "record_write_offset_ms": offset,
        "criterion_2_trace": trace.get("pass"),
        "trace_reload_writes": trace.get("reload_writes"),
        "trace_reload_writes_unlocked": trace.get("reload_writes_preceded_by_unlock"),
        "criterion_3_while_kicking": ok_while,
        "criterion_3_after_stop": ok_after,
    }


def reset_run(rd):
    after = ""
    p = os.path.join(rd, "after-reset.txt")
    if os.path.exists(p):
        after = open(p, errors="replace").read()
    events = [e["event"] for e in load_events(os.path.join(rd, "qmp-events.jsonl"))]
    rec_ok = '"event":"kicks_stopped"' in after
    flag = "previous_reboot=1" in after
    serial = open(os.path.join(rd, "serial.log"), errors="replace").read()
    boots = serial.count("Startup complete")
    stage1 = "i6300esb_timer_expired" in open(os.path.join(rd, "qemu-stdout.txt"), errors="replace").read()
    return {
        "run": os.path.basename(rd),
        "qmp_events": events,
        "boots_seen_on_serial": boots,
        "model_stage1_expiry_logged": stage1,
        "guest_rebooted": boots >= 2,
        "record_intact_after_reset": rec_ok,
        "device_previous_reboot_flag": flag,
        "criterion_4": boots >= 2 and rec_ok and flag,
    }


def main() -> int:
    root, out = sys.argv[1], sys.argv[2]
    pauses = [pause_run(d) for d in sorted(glob.glob(os.path.join(root, "e1-pause-*")))]
    resets = [reset_run(d) for d in sorted(glob.glob(os.path.join(root, "e1-reset-*")))]
    summary = {
        "note": "QEMU virtual time; functional behaviour of the test program against the emulated i6300esb, not QNX performance.",
        "criterion_1_enumeration": "pass (pci-tool lists 8086:25ab on -machine pc; see docs/lab-log.md)",
        "criterion_2_pass_runs": sum(1 for r in pauses if r["criterion_2_trace"]),
        "criterion_3_while_kicking_pass_runs": sum(1 for r in pauses if r["criterion_3_while_kicking"]),
        "criterion_3_after_stop_pass_runs": sum(1 for r in pauses if r["criterion_3_after_stop"]),
        "criterion_4_pass_runs": sum(1 for r in resets if r["criterion_4"]),
        "pause_runs": pauses,
        "reset_runs": resets,
    }
    n_p, n_r = len(pauses), len(resets)
    summary["e1_pass"] = (
        n_p == 5 and n_r == 5
        and summary["criterion_2_pass_runs"] == 5
        and summary["criterion_3_while_kicking_pass_runs"] == 5
        and summary["criterion_3_after_stop_pass_runs"] == 5
        and summary["criterion_4_pass_runs"] == 5
    )
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    with open(out, "w") as fh:
        json.dump(summary, fh, indent=1)
    print(json.dumps({k: v for k, v in summary.items() if not k.endswith("_runs") or isinstance(v, int)}, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
