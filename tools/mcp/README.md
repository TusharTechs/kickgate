# Kickgate operator MCP server

`kickgate_mcp.py` lets an AI assistant answer an operator's questions about a fleet of Kickgate stations, from the stations' own read-only telemetry (`kgwebd`). Example questions:

- "Which stations need attention?"
- "What happened at river-gauge-12 overnight, and what should I do?"

```json
{ "command": "python3", "args": ["/path/to/kickgate/tools/mcp/kickgate_mcp.py"],
  "env": { "KICKGATE_STATIONS": "http://127.0.0.1:8177,http://127.0.0.1:8178,http://127.0.0.1:8179" } }
```

| Tool | Answers |
|---|---|
| `fleet_attention` | which stations need a human, most urgent first |
| `list_stations` | every station's state in one line |
| `station_status` | services, progress, escalation rungs, watchdog, degraded mode, last CPU culprit |
| `explain` | the station's own plain-English account (`kgctl why`) |
| `history` | recorded decisions across boots, as a timeline |
| `incident_report` | a Markdown report: current state, timeline, last reset decision, follow-ups for a human |

**Design rule: the AI reads, the station decides.** Every tool is read-only (`readOnlyHint`), and none can restart, inject or reconfigure anything. Recovery decisions are made on the QNX station by deterministic code that runs above the services' priority, whether or not any network or model is available. The follow-ups in `incident_report` are rule-based, so the same records always produce the same advice.

Standard library only (Python 3.11+). Tested by `tests/host/test_operator_mcp.py` against a fake station.
