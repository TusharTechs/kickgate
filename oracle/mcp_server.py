#!/usr/bin/env python3
"""qdrv-oracle as an MCP server (stdio, JSON-RPC 2.0, one message per line). Stdlib only.

Lets a coding agent that is writing a QNX driver for a QEMU-emulated device read the
device's protocol spec, get the QEMU options that make a run judgeable, and have a
recorded run judged, with every violated rule explained. The oracle judges what the
driver did to the device (QEMU's own trace) and what the device did in response (QEMU's
watchdog events); it never reads the driver's code.

    python3 oracle/mcp_server.py

Example client configuration (any MCP client that launches stdio servers):
    {"command": "python3", "args": ["/path/to/kickgate/oracle/mcp_server.py"]}
"""
import glob
import json
import os
import sys
import tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import qdrv_oracle  # noqa: E402

SPECS = os.path.join(HERE, "specs")
PROTOCOL = "2025-06-18"


def specs():
    out = {}
    for p in sorted(glob.glob(os.path.join(SPECS, "*.toml"))):
        d = tomllib.load(open(p, "rb"))["device"]
        out[d["name"]] = {"path": p, "pci_id": f"{d['vendor']:04x}:{d['device']:04x}"}
    return out


def spec_path(device):
    s = specs()
    if device not in s:
        raise ValueError(f"unknown device '{device}'; known: {', '.join(s) or 'none'}")
    return s[device]["path"]


def readable(path, what):
    if not path:
        return None
    p = os.path.abspath(os.path.expanduser(path))
    if not os.path.isfile(p):
        raise ValueError(f"{what}: no such file: {p}")
    return p


def t_list_device_specs(_a):
    return {name: {"pci_id": v["pci_id"], "rules": sorted(qdrv_oracle.rules(v["path"]))} for name, v in specs().items()}


def t_get_device_spec(a):
    p = spec_path(a["device"])
    return {"device": a["device"], "spec_toml": open(p).read(), "rules": qdrv_oracle.rules(p)}


def t_explain_rule(a):
    r = qdrv_oracle.rules(spec_path(a["device"]))
    rid = a["rule"].upper()
    if rid not in r:
        raise ValueError(f"unknown rule '{a['rule']}'; rules: {', '.join(sorted(r))}")
    kind = "protocol (register accesses seen in QEMU's trace)" if rid.startswith("P") else "behaviour (device response seen in QEMU's events)"
    return {"rule": rid, "kind": kind, "text": r[rid]}


def t_qemu_options(a):
    spec_path(a["device"])
    out = a.get("run_dir", "run/my-driver")
    return {
        "add_to_qemu": ["-device", a["device"], "-action", "watchdog=pause",
                        "-icount", "shift=0,sleep=off",
                        "-trace", "pci_cfg_write", "-trace", "memory_region_ops_write",
                        "-D", f"{out}/qemu-trace.log",
                        "-serial", f"file:{out}/serial.log",
                        "-qmp", f"unix:{out}/qmp.sock,server,nowait"],
        "then": [f"record QMP events from {out}/qmp.sock into {out}/qmp-events.jsonl (one JSON object per line)",
                 "in the guest, print 'wdt-exercise: phase …', 'wdt-exercise: kick …' and 'wdt-exercise: stopped' "
                 "markers on the serial console (see oracle/exercise/wdt-exercise.c)",
                 "call check_driver_run with the three files"],
        "notes": "Virtual time (-icount) makes the expiry window checkable; results describe the driver against QEMU's model only.",
    }


def t_check_driver_run(a):
    verdict = qdrv_oracle.judge(spec_path(a.get("device", "i6300esb")), readable(a["trace"], "trace"),
                                readable(a.get("serial"), "serial"), readable(a.get("qmp_events"), "qmp_events"),
                                a.get("scenario", "kickstop"), float(a.get("timeout_ms", 0) or 0))
    r = qdrv_oracle.rules(spec_path(a.get("device", "i6300esb")))
    for v in verdict["violations"]:
        v["rule_text"] = r.get(v["rule"], "")
    if not a.get("serial"):
        verdict["note"] = "no serial log given: behaviour rules (B*) were not checked"
    return verdict


TOOLS = [
    ("list_device_specs", "List the emulated devices the oracle has a protocol spec for, with their PCI ids and rule ids.",
     {"type": "object", "properties": {}}, t_list_device_specs),
    ("get_device_spec", "Return a device's protocol spec (register map, widths, unlock sequence, values) and its rules: "
     "what a correct driver must do. Read this before writing or changing a driver.",
     {"type": "object", "properties": {"device": {"type": "string", "description": "e.g. i6300esb"}}, "required": ["device"]},
     t_get_device_spec),
    ("explain_rule", "Explain one oracle rule (e.g. P3 or B2) of a device spec.",
     {"type": "object", "properties": {"device": {"type": "string"}, "rule": {"type": "string"}}, "required": ["device", "rule"]},
     t_explain_rule),
    ("qemu_options", "QEMU options and steps that make a driver run judgeable: trace events, virtual time, serial and QMP capture.",
     {"type": "object", "properties": {"device": {"type": "string"}, "run_dir": {"type": "string"}}, "required": ["device"]},
     t_qemu_options),
    ("check_driver_run", "Judge one recorded run of a driver: accepted or rejected, with every violated rule explained. "
     "Needs QEMU's trace (.log or .log.gz); the serial log and QMP events add the behaviour checks.",
     {"type": "object", "properties": {
         "device": {"type": "string", "default": "i6300esb"},
         "trace": {"type": "string", "description": "path to qemu-trace.log or qemu-trace.log.gz"},
         "serial": {"type": "string", "description": "path to the guest serial log"},
         "qmp_events": {"type": "string", "description": "path to QMP events, one JSON object per line"},
         "scenario": {"type": "string", "enum": ["kickstop", "adopt"], "default": "kickstop"},
         "timeout_ms": {"type": "number", "description": "programmed timeout; default: derived from the trace"}},
      "required": ["trace"]},
     t_check_driver_run),
]


def handle(msg):
    method, mid = msg.get("method"), msg.get("id")
    if mid is None:
        return None                                   # notification
    if method == "initialize":
        result = {"protocolVersion": msg.get("params", {}).get("protocolVersion", PROTOCOL),
                  "capabilities": {"tools": {}},
                  "serverInfo": {"name": "qdrv-oracle", "version": "0.1.0"},
                  "instructions": "Judge QNX drivers for QEMU-emulated devices from QEMU's own trace and events. "
                                  "Start with get_device_spec; after a run, call check_driver_run."}
    elif method == "ping":
        result = {}
    elif method == "tools/list":
        result = {"tools": [{"name": n, "description": d, "inputSchema": s} for n, d, s, _ in TOOLS]}
    elif method == "tools/call":
        p = msg.get("params", {})
        fn = {n: f for n, _, _, f in TOOLS}.get(p.get("name"))
        if fn is None:
            return {"jsonrpc": "2.0", "id": mid, "error": {"code": -32602, "message": f"unknown tool {p.get('name')}"}}
        try:
            out, err = fn(p.get("arguments") or {}), False
        except (ValueError, KeyError, OSError) as e:
            out, err = {"error": str(e)}, True
        result = {"content": [{"type": "text", "text": json.dumps(out, indent=1)}], "isError": err}
    else:
        return {"jsonrpc": "2.0", "id": mid, "error": {"code": -32601, "message": f"method not found: {method}"}}
    return {"jsonrpc": "2.0", "id": mid, "result": result}


def main() -> int:
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except json.JSONDecodeError:
            reply = {"jsonrpc": "2.0", "id": None, "error": {"code": -32700, "message": "parse error"}}
        else:
            reply = handle(msg)
        if reply is not None:
            sys.stdout.write(json.dumps(reply) + "\n")
            sys.stdout.flush()
    return 0


if __name__ == "__main__":
    sys.exit(main())
