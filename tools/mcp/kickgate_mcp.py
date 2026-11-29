#!/usr/bin/env python3
"""Kickgate operator MCP server: lets an AI assistant answer "what happened at this
station, and what should I do?" from the fleet's own telemetry (kgwebd).

Read-only by design, like kgwebd: there is no tool that restarts, injects or
reconfigures anything. Decisions stay on the station, deterministic; the assistant
only reads and explains. Stdio JSON-RPC 2.0 (one message per line), standard library only.

    KICKGATE_STATIONS="http://127.0.0.1:8177,http://127.0.0.1:8178" python3 tools/mcp/kickgate_mcp.py
    python3 tools/mcp/kickgate_mcp.py --station http://10.0.0.7:8177 --station ...

Example client configuration:
    {"command": "python3", "args": ["/path/to/kickgate/tools/mcp/kickgate_mcp.py"],
     "env": {"KICKGATE_STATIONS": "http://127.0.0.1:8177,http://127.0.0.1:8178"}}
"""
import json
import os
import sys
import urllib.error
import urllib.request

PROTOCOL = "2025-06-18"
TIMEOUT = 3.0
RUNG = {"healthy": 0, "service-restart": 1, "group-restart": 2, "hardware-reset": 3}


def station_urls():
    urls = []
    args = sys.argv[1:]
    while args:
        a = args.pop(0)
        if a == "--station" and args:
            urls.append(args.pop(0))
    if not urls:
        urls = [u for u in os.environ.get("KICKGATE_STATIONS", "http://127.0.0.1:8177").split(",") if u.strip()]
    return [u.strip().rstrip("/") for u in urls]


def get(url, path, as_json=True):
    with urllib.request.urlopen(url + path, timeout=TIMEOUT) as r:
        body = r.read().decode("utf-8", "replace")
    return json.loads(body) if as_json else body


class Fleet:
    def __init__(self, urls):
        self.urls = urls
        self.names = {}

    def resolve(self, station):
        """a station name (as kgwebd reports it), its URL, or its index"""
        if station is None:
            raise ValueError("station is required; call list_stations first")
        s = str(station).strip()
        if s in self.urls:
            return s
        if s.isdigit() and int(s) < len(self.urls):
            return self.urls[int(s)]
        for u in self.urls:
            if self.names.get(u) == s:
                return u
        self.refresh_names()
        for u in self.urls:
            if self.names.get(u) == s:
                return u
        raise ValueError(f"unknown station '{s}'; known: {', '.join(self.names.get(u, u) for u in self.urls)}")

    def refresh_names(self):
        for u in self.urls:
            try:
                self.names[u] = get(u, "/v1/status").get("station", u)
            except (OSError, ValueError, urllib.error.URLError):
                pass


def summarize(status):
    k = status.get("kickgated")
    if not k:
        return {"state": "kickgated-not-running", "headline": "kickgated is not answering on this station"}
    svcs = k.get("services", [])
    stalled = [s["name"] for s in svcs if RUNG.get(s.get("rung"), 0) > 0 or not s.get("connected")
               or s.get("since_progress_ms", 0) > s.get("window_ms", 0)]
    c = k.get("culprit")
    if not k.get("kicking"):
        state, head = "reset-pending", f"Watchdog no longer kicked: {', '.join(stalled) or 'services'} did not recover; a hardware reset is coming."
    elif k.get("degraded"):
        state, head = "degraded", f"Degraded mode after {k.get('consecutive_watchdog_resets')} watchdog resets in a row; " + \
            (f"{', '.join(stalled)} still failing; healthy services keep running." if stalled else "all services currently working.")
    elif stalled:
        state, head = "recovering", f"{', '.join(stalled)} not doing work; Kickgate is acting."
    elif c and status.get("culprit_alive"):
        state, head = "healthy-contained", (f"All services working; {c['name']} (pid {c['pid']}) is paused (SIGSTOP) after raising its priority again."
                                            if c.get("stopped") else
                                            f"All services working; {c['name']} (pid {c['pid']}) is held at priority {c.get('demoted_to')} after starving them.")
    else:
        state, head = "healthy", "All services working; the hardware watchdog is kicked on proof of progress."
    return {"state": state, "headline": head, "boot": k.get("boot"), "degraded": k.get("degraded"),
            "kicking": k.get("kicking"), "consecutive_watchdog_resets": k.get("consecutive_watchdog_resets"),
            "services": [{"name": s["name"], "priority": s.get("priority"), "rung": s.get("rung"), "work": s.get("work"),
                          "doing_work": s["name"] not in stalled, "incidents_this_boot": s.get("incidents")} for s in svcs],
            "culprit": dict(c, still_running=status.get("culprit_alive")) if c else None}


def follow_ups(records, status, cause):
    """Rule-based next steps for a human. Deterministic: the same records give the same advice."""
    out = []
    k = status.get("kickgated") or {}
    demoted, stopped = {}, {}
    for r in records:
        if r.get("event") == "simultaneous-stall" and r.get("culprit"):
            c = r["culprit"]
            if r.get("action") == "demoted":
                demoted[c["name"]] = c
            elif r.get("action") == "stopped":
                stopped[c["name"]] = c
    for name, c in demoted.items():
        if name in stopped:
            continue
        via = c.get("via_server")
        if via:
            out.append(f"'{name}' (pid {c['pid']}) kept the server '{via['name']}' busy at priority {c['priority']}, above the "
                       f"critical services; Kickgate lowered the client, not the server. Find out why it polls so hard, "
                       f"or give it a lower configured priority.")
        else:
            out.append(f"Find out why '{name}' (pid {c['pid']}) ran at priority {c['priority']}, above the critical services. "
                       f"Kickgate lowered it to {c.get('demoted_to')}, but that is containment, not a fix: give it a lower "
                       f"configured priority or move it off this station.")
    for name, c in stopped.items():
        out.append(f"'{name}' (pid {c['pid']}) is PAUSED: it raised its priority again after Kickgate lowered it. Fix or remove "
                   f"it, then resume it if it should still run (kill -CONT {c['pid']}), or end it.")
    nodemote = [r for r in records if r.get("event") == "simultaneous-stall" and r.get("action") != "demoted"]
    if nodemote:
        out.append("Several services stalled together with no CPU hog above them: look for a shared dependency "
                   "(storage, network, a lock or a peripheral) rather than at the services one by one.")
    if k.get("degraded"):
        failing = [s["name"] for s in k.get("services", []) if RUNG.get(s.get("rung"), 0) > 0]
        out.append(f"The station is in degraded mode: {', '.join(failing) or 'a service'} fails again after every reset, "
                   "so the fault persists across reboots (configuration, stored data or hardware). Fix it, then restart "
                   "the service; Kickgate leaves degraded mode after 60 s of healthy running.")
    stops = {}
    for r in records:
        if r.get("event") == "stop-kicking":
            for n in r.get("stalled") or [r.get("service")]:
                stops[n] = stops.get(n, 0) + 1
    for n, c in stops.items():
        if c >= 2 and not k.get("degraded"):
            out.append(f"{n} has led to {c} hardware resets in the recorded history: the fault survives a reboot. "
                       "Kickgate enters degraded mode (no more resets) after 3 in a row; fix the cause before then if you can.")
    prev = (cause or {}).get("previous_boot")
    if prev and prev.get("cause") == "service-stalled":
        out.append(f"The last hardware reset was Kickgate's decision: {', '.join(prev.get('stalled') or [prev.get('service')])} "
                   "made no progress after service and group restarts.")
    if prev and prev.get("cause") == "watchdog-driver-unavailable":
        out.append("The last hardware reset happened because the watchdog driver stopped answering: check qwdtd's log and slm.")
    if any(r.get("event") == "boot" and r.get("previous_reset") == "watchdog" and r.get("previous_cause") == "unrecorded"
           for r in records):
        out.append("A watchdog reset happened with no saved reason: something prevented Kickgate from running at all, "
                   "for example a program above its priority (40). Check what runs above it.")
    drv = [r for r in records if r.get("event") == "watchdog-driver-reconnected"]
    if drv:
        out.append(f"The watchdog driver was restarted {len(drv)} time(s); "
                   + ("each time it adopted the running timer, so no reset was needed. " if all(r.get("adopted_running_timer") for r in drv) else "")
                   + "Check why it exited.")
    ref = sorted({r.get("service") for r in records if r.get("event") == "register-refused"})
    if ref:
        out.append(f"A process tried to register as {', '.join(ref)}, which is not in the configuration: a misconfigured "
                   "deployment, or something impersonating a service.")
    if not out:
        out.append("Nothing needs attention: no incidents in the recorded history.")
    return out


SAY = {
    "simultaneous-stall": lambda r: (f"{', '.join(r.get('stalled', []))} stalled together; " +
                                     (f"{r['culprit']['name']} (pid {r['culprit']['pid']}) raised its priority again and was paused (SIGSTOP)"
                                      if r.get("action") == "stopped" and r.get("culprit") else
                                      f"{r['culprit']['name']} (pid {r['culprit']['pid']}, priority {r['culprit']['priority']}) was taking the CPU"
                                      + (f" through the server {r['culprit']['via_server']['name']}" if r['culprit'].get('via_server') else "")
                                      + f" and was lowered to {r['culprit'].get('demoted_to')}"
                                      if r.get("action") == "demoted" and r.get("culprit") else "no process above them was using the CPU")),
    "simultaneous-stall-cleared": lambda r: f"{', '.join(r.get('services', []))} doing work again, nothing restarted",
    "restart-service": lambda r: f"restarted {r.get('service')} (attempt {r.get('attempt')})",
    "restart-group": lambda r: f"{r.get('service')} still stuck: restarted group {r.get('group')}",
    "recovered": lambda r: f"{r.get('service')} doing work again",
    "stop-kicking": lambda r: f"{', '.join(r.get('stalled') or [r.get('service', '')])} did not recover: cause saved, watchdog kicks stopped",
    "boot": lambda r: ("started after a watchdog reset" + (" (degraded mode)" if r.get("degraded") else "")) if r.get("previous_reset") == "watchdog" else "started normally",
    "watchdog-driver-reconnected": lambda r: "watchdog driver restarted" + (", adopted the running timer" if r.get("adopted_running_timer") else ""),
    "watchdog-driver-unreachable": lambda r: "watchdog driver not answering",
    "stable": lambda r: "healthy long enough after resets: reset loop over",
    "register-refused": lambda r: f"refused a registration as {r.get('service')} (pid {r.get('pid')})",
    "daemon-restart": lambda r: "kickgated restarted",
}


def timeline(records):
    out = []
    for r in records:
        f = SAY.get(r.get("event"))
        if f:
            out.append({"boot": r.get("boot"), "event": r.get("event"), "what": f(r)})
    return out


class Tools:
    def __init__(self, fleet):
        self.f = fleet

    def list_stations(self, a):
        out = []
        for u in self.f.urls:
            try:
                st = get(u, "/v1/status")
                self.f.names[u] = st.get("station", u)
                s = summarize(st)
                out.append({"station": st.get("station"), "url": u, "state": s["state"], "headline": s["headline"], "boot": s.get("boot")})
            except (OSError, ValueError, urllib.error.URLError) as e:
                out.append({"station": self.f.names.get(u), "url": u, "state": "unreachable", "headline": f"no answer: {e}"})
        return {"stations": out}

    def station_status(self, a):
        u = self.f.resolve(a.get("station"))
        st = get(u, "/v1/status")
        return dict(summarize(st), station=st.get("station"), url=u)

    def explain(self, a):
        u = self.f.resolve(a.get("station"))
        return {"station": self.f.names.get(u, u), "why": get(u, "/v1/why", as_json=False)}

    def history(self, a):
        u = self.f.resolve(a.get("station"))
        lim = max(1, min(1000, int(a.get("limit", 100))))
        h = get(u, f"/v1/history?limit={lim}")
        return {"station": h.get("station"), "total_records": h.get("total"), "timeline": timeline(h.get("records", []))}

    def incident_report(self, a):
        u = self.f.resolve(a.get("station"))
        st = get(u, "/v1/status")
        h = get(u, "/v1/history?limit=1000")
        cause = get(u, "/v1/cause")
        why = get(u, "/v1/why", as_json=False)
        recs = h.get("records", [])
        s = summarize(st)
        lines = [f"# Incident report: {st.get('station')}", "",
                 f"**Now:** {s['headline']}", "",
                 "## What the station says", "", "```text", why.rstrip(), "```", "",
                 "## Timeline (all boots in the history)", ""]
        lines += [f"- boot {t['boot']}: {t['what']}" for t in timeline(recs)] or ["- no incidents recorded"]
        pc = cause.get("previous_boot")
        lines += ["", "## Last reset decision", ""]
        if pc and pc.get("cause") == "service-stalled":
            cul = pc.get("culprit")
            lines.append(f"Boot {pc.get('boot')} ended by Kickgate's decision: {', '.join(pc.get('stalled') or [pc.get('service')])} "
                         f"made no progress for {pc.get('stalled_ms')} ms (window {pc.get('window_ms')} ms) after "
                         f"{pc.get('service_restarts')} service restarts and a group restart"
                         + (f"; {cul['name']} (pid {cul['pid']}) had been taking the CPU." if cul else "; no CPU culprit was found."))
        elif pc:
            lines.append(f"Boot {pc.get('boot')} ended because: {pc.get('cause')} ({pc.get('decision', '')}).")
        else:
            lines.append("None recorded: the last boot did not end in a Kickgate reset decision.")
        lines += ["", "## Suggested follow-up", ""] + [f"- {x}" for x in follow_ups(recs, st, cause)]
        lines += ["", "_Generated from the station's own records (kgwebd). Kickgate decided on the station; this report only explains._"]
        return {"station": st.get("station"), "report_markdown": "\n".join(lines)}

    def fleet_attention(self, a):
        """stations that need a human, most urgent first"""
        order = {"unreachable": 0, "reset-pending": 1, "degraded": 2, "recovering": 3, "kickgated-not-running": 1, "healthy-contained": 4, "healthy": 9}
        sts = self.list_stations(a)["stations"]
        need = sorted([s for s in sts if s["state"] != "healthy"], key=lambda s: order.get(s["state"], 5))
        return {"needs_attention": need, "healthy": [s["station"] or s["url"] for s in sts if s["state"] == "healthy"]}


SCHEMA_STATION = {"type": "object", "properties": {"station": {"type": "string", "description": "station name, URL or index from list_stations"}}, "required": ["station"]}
TOOLS = [
    ("list_stations", "List the configured Kickgate stations with their current state and a one-line headline.", {"type": "object", "properties": {}}),
    ("fleet_attention", "The stations that need a human, most urgent first (unreachable, reset pending, degraded, recovering, hog contained).", {"type": "object", "properties": {}}),
    ("station_status", "One station's state: each service's progress and escalation rung, the watchdog, degraded mode, the last CPU culprit.", SCHEMA_STATION),
    ("explain", "The station's own plain-English account of what is true now and what Kickgate did this boot (kgctl why).", SCHEMA_STATION),
    ("history", "The station's recorded decisions across boots as a timeline (stalls, culprits, restarts, resets, recoveries).",
     {"type": "object", "properties": {"station": {"type": "string"}, "limit": {"type": "integer", "minimum": 1, "maximum": 1000, "default": 100}}, "required": ["station"]}),
    ("incident_report", "A Markdown incident report for one station: current state, the station's account, timeline, last reset decision and rule-based follow-ups for a human.", SCHEMA_STATION),
]


def handle(tools, msg):
    method, mid = msg.get("method"), msg.get("id")
    if mid is None:
        return None
    if method == "initialize":
        result = {"protocolVersion": msg.get("params", {}).get("protocolVersion", PROTOCOL), "capabilities": {"tools": {}},
                  "serverInfo": {"name": "kickgate-operator", "version": "0.1.0"},
                  "instructions": "Read-only view of a fleet of QNX stations supervised by Kickgate. Start with fleet_attention or "
                                  "list_stations; use explain or incident_report to answer why something happened. Nothing here "
                                  "changes a station: recovery decisions are made on the station itself."}
    elif method == "ping":
        result = {}
    elif method == "tools/list":
        result = {"tools": [{"name": n, "description": d, "inputSchema": s, "annotations": {"readOnlyHint": True, "openWorldHint": False}} for n, d, s in TOOLS]}
    elif method == "tools/call":
        p = msg.get("params", {})
        name = p.get("name")
        if name not in {n for n, _, _ in TOOLS}:
            return {"jsonrpc": "2.0", "id": mid, "error": {"code": -32602, "message": f"unknown tool {name}"}}
        try:
            out, err = getattr(tools, name)(p.get("arguments") or {}), False
        except (ValueError, KeyError, OSError, urllib.error.URLError) as e:
            out, err = {"error": str(e)}, True
        text = out["report_markdown"] if name == "incident_report" and not err else json.dumps(out, indent=1)
        result = {"content": [{"type": "text", "text": text}], "isError": err}
    else:
        return {"jsonrpc": "2.0", "id": mid, "error": {"code": -32601, "message": f"method not found: {method}"}}
    return {"jsonrpc": "2.0", "id": mid, "result": result}


def main() -> int:
    tools = Tools(Fleet(station_urls()))
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except json.JSONDecodeError:
            reply = {"jsonrpc": "2.0", "id": None, "error": {"code": -32700, "message": "parse error"}}
        else:
            reply = handle(tools, msg)
        if reply is not None:
            sys.stdout.write(json.dumps(reply) + "\n")
            sys.stdout.flush()
    return 0


if __name__ == "__main__":
    sys.exit(main())
