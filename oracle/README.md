# qdrv-oracle

Accepts or rejects a QNX driver for a QEMU-emulated device **from the outside**. It never reads the driver's code. It reconstructs every configuration cycle and BAR access the driver made from QEMU's own trace, checks them against a declarative device spec (`specs/*.toml`, rules P1–P8), and checks the device's response from QEMU's watchdog events (rules B1–B2). A frozen suite of 20 broken drivers (`mutants/`) shows what the rules catch.

```bash
python3 oracle/qdrv_oracle.py check --spec oracle/specs/i6300esb.toml \
    --trace run/x/qemu-trace.log.gz --serial run/x/serial.log --qmp run/x/qmp-events.jsonl
```

## For coding agents: MCP server

`oracle/mcp_server.py` exposes the oracle to any MCP client over stdio (Python 3.11+, standard library only):

```json
{ "command": "python3", "args": ["/path/to/kickgate/oracle/mcp_server.py"] }
```

| Tool | What it gives the agent |
|---|---|
| `get_device_spec` | the register protocol a correct driver must follow, and the rules |
| `qemu_options` | the QEMU options that make a run judgeable (trace events, virtual time, serial, QMP) |
| `check_driver_run` | accepted or rejected, with every violated rule and its explanation |
| `explain_rule` | one rule in plain words |
| `list_device_specs` | the devices with a spec |

The intended loop: an agent reads the spec, writes or changes the driver, boots it in QEMU with the given options, and asks for a verdict. It iterates until the run is accepted, and the acceptance does not come from the agent's own tests. The oracle describes the driver against QEMU's model only. Adding a device means writing its spec and, if its protocol needs new checks, extending `check_protocol`.
