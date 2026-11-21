#!/usr/bin/env python3
"""Host test for the qdrv-oracle MCP server: protocol handshake and tools that need no run data."""
import json
import os
import subprocess
import sys

SERVER = os.path.join(os.path.dirname(__file__), "..", "..", "oracle", "mcp_server.py")
msgs = [
    {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "t", "version": "0"}}},
    {"jsonrpc": "2.0", "method": "notifications/initialized"},
    {"jsonrpc": "2.0", "id": 2, "method": "tools/list"},
    {"jsonrpc": "2.0", "id": 3, "method": "tools/call", "params": {"name": "explain_rule", "arguments": {"device": "i6300esb", "rule": "P3"}}},
    {"jsonrpc": "2.0", "id": 4, "method": "tools/call", "params": {"name": "get_device_spec", "arguments": {"device": "no-such-device"}}},
    {"jsonrpc": "2.0", "id": 5, "method": "tools/call", "params": {"name": "check_driver_run", "arguments": {"trace": "/no/such/trace.log"}}},
    {"jsonrpc": "2.0", "id": 6, "method": "no/such/method"},
]
out = subprocess.run([sys.executable, SERVER], input="\n".join(json.dumps(m) for m in msgs) + "\n",
                     capture_output=True, text=True, timeout=30).stdout.splitlines()
r = {m["id"]: m for m in map(json.loads, out)}
fails = 0
def check(cond, what):
    global fails
    if not cond:
        fails += 1
        print("FAIL", what)
check(len(out) == 6, "one reply per request, none for the notification")
check(r[1]["result"]["serverInfo"]["name"] == "qdrv-oracle", "initialize")
check({t["name"] for t in r[2]["result"]["tools"]} >= {"get_device_spec", "check_driver_run", "explain_rule"}, "tools/list")
check("previous-reboot flag" in json.loads(r[3]["result"]["content"][0]["text"])["text"], "explain_rule P3")
check(r[4]["result"]["isError"] is True, "unknown device is a tool error")
check(r[5]["result"]["isError"] is True, "missing trace is a tool error")
check(r[6]["error"]["code"] == -32601, "unknown method")
print(f"oracle MCP: {7 - fails}/7 checks pass")
sys.exit(1 if fails else 0)
