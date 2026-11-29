#!/usr/bin/env python3
"""Host test for the Kickgate operator MCP server against a fake kgwebd (canned records)."""
import json
import os
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, HTTPServer

SERVER = os.path.join(os.path.dirname(__file__), "..", "..", "tools", "mcp", "kickgate_mcp.py")
CUL = {"pid": 77, "tid": 1, "name": "hog", "priority": 20, "ran_ms": 200, "window_ms": 203, "demoted_to": 1}
STATUS = {"station": "mast-1", "culprit_alive": True, "kickgated": {
    "boot": 4, "priority": 40, "mode": "progress", "degraded": True, "kicking": True, "kicks": 9, "kick_failures": 0,
    "consecutive_watchdog_resets": 3, "culprit": CUL, "services": [
        {"name": "sampler", "pid": 1, "priority": 12, "connected": True, "critical": True, "window_ms": 2000, "since_progress_ms": 10, "work": 5, "rung": "healthy", "incidents": 0},
        {"name": "uplink", "pid": 2, "priority": 11, "connected": True, "critical": True, "window_ms": 3000, "since_progress_ms": 9000, "work": 0, "rung": "group-restart", "incidents": 1}]}}
RECORDS = [
    {"boot": 3, "event": "stop-kicking", "service": "uplink", "stalled": ["uplink"]},
    {"boot": 4, "event": "boot", "previous_reset": "watchdog", "degraded": True, "previous_cause": {"cause": "service-stalled"}},
    {"boot": 4, "event": "simultaneous-stall", "stalled": ["sampler", "uplink"], "culprit": CUL, "action": "demoted"},
    {"boot": 4, "event": "watchdog-driver-reconnected", "adopted_running_timer": True, "missed_kicks": False},
    {"boot": 4, "event": "register-refused", "service": "intruder", "pid": 9},
    {"boot": 4, "event": "simultaneous-stall", "stalled": ["sampler"], "action": "stopped",
     "culprit": {"pid": 88, "name": "logpack", "priority": 20, "demoted_to": 1, "stopped": True}},
    {"boot": 4, "event": "simultaneous-stall", "stalled": ["uplink"], "action": "demoted",
     "culprit": {"pid": 91, "name": "confq", "priority": 20, "demoted_to": 1, "via_server": {"pid": 90, "name": "confd"}}},
]
CAUSE = {"station": "mast-1", "this_boot": None, "previous_boot": {"cause": "service-stalled", "service": "uplink", "stalled": ["uplink"],
                                                                   "culprit": None, "stalled_ms": 3400, "window_ms": 3000, "service_restarts": 2, "boot": 3}}


class Fake(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        path = self.path.split("?")[0]
        body = {"/v1/status": STATUS, "/v1/history": {"station": "mast-1", "total": len(RECORDS), "records": RECORDS},
                "/v1/cause": CAUSE}.get(path)
        text = json.dumps(body) if body is not None else ("Now\n  1 of 2 services are not doing work: uplink.\n" if path == "/v1/why" else None)
        self.send_response(200 if text else 404)
        self.end_headers()
        self.wfile.write((text or "").encode())


srv = HTTPServer(("127.0.0.1", 0), Fake)
threading.Thread(target=srv.serve_forever, daemon=True).start()
url = f"http://127.0.0.1:{srv.server_address[1]}"
msgs = [
    {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}},
    {"jsonrpc": "2.0", "id": 2, "method": "tools/list"},
    {"jsonrpc": "2.0", "id": 3, "method": "tools/call", "params": {"name": "fleet_attention", "arguments": {}}},
    {"jsonrpc": "2.0", "id": 4, "method": "tools/call", "params": {"name": "incident_report", "arguments": {"station": "mast-1"}}},
    {"jsonrpc": "2.0", "id": 5, "method": "tools/call", "params": {"name": "station_status", "arguments": {"station": "nope"}}},
    {"jsonrpc": "2.0", "id": 6, "method": "tools/call", "params": {"name": "history", "arguments": {"station": "0", "limit": 5}}},
]
out = subprocess.run([sys.executable, SERVER, "--station", url, "--station", "http://127.0.0.1:9"],
                     input="\n".join(map(json.dumps, msgs)) + "\n", capture_output=True, text=True, timeout=60).stdout.splitlines()
r = {m["id"]: m for m in map(json.loads, out)}
fails = 0


def check(c, what):
    global fails
    if not c:
        fails += 1
        print("FAIL", what)


tools = r[2]["result"]["tools"]
check(all(t["annotations"]["readOnlyHint"] for t in tools), "every tool is read-only")
check(not any(w in t["name"] for t in tools for w in ("restart", "inject", "kill", "set", "clear")), "no mutating tool names")
att = json.loads(r[3]["result"]["content"][0]["text"])
check([s["state"] for s in att["needs_attention"]][:2] == ["unreachable", "degraded"], "most urgent first")
rep = r[4]["result"]["content"][0]["text"]
check(rep.startswith("# Incident report: mast-1"), "report title")
check("Degraded mode" in rep and "persists across reboots" in rep, "degraded follow-up")
check("'hog' (pid 77) ran at priority 20" in rep, "culprit follow-up")
check("adopted the running timer" in rep, "driver follow-up")
check("intruder" in rep, "impersonation follow-up")
check("Boot 3 ended by Kickgate's decision: uplink made no progress" in rep, "last reset decision in words")
check(r[5]["result"]["isError"] is True, "unknown station is an error")
hist = json.loads(r[6]["result"]["content"][0]["text"])
check(len(hist["timeline"]) == 7, "timeline")
check("'logpack' (pid 88) is PAUSED" in rep, "paused follow-up")
check("kept the server 'confd' busy" in rep, "client-through-server follow-up")
print(f"operator MCP: {13 - fails}/13 checks pass")
srv.shutdown()
sys.exit(1 if fails else 0)
