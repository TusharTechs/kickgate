#!/usr/bin/env python3
"""E1 criterion 2: check the register protocol seen by QEMU for the i6300esb.

    check_trace.py <qemu-trace.log> <bar0-hex> [--kicks N]

Reads QEMU trace lines (pci_cfg_write, memory_region_ops_write) and checks:
  * config writes to offsets 0x60 (16-bit) and 0x68 (8-bit) of the watchdog device,
  * every write of the reload value 0x100 at BAR0+0x0c is immediately preceded by
    writes of 0x80 then 0x86 to the same register (the unlock sequence),
  * the number of reload writes is at least the expected kick count.
Prints a JSON verdict.
"""
import json
import re
import sys

CFG = re.compile(r"pci_cfg_write\s+(?P<dev>\S+)\s+(?P<bus>[0-9a-f]+):(?P<slot>[0-9a-f]+)(?:\.\d+)?\s+@0x(?P<off>[0-9a-f]+)\s+<-\s+0x(?P<val>[0-9a-f]+)", re.I)
MMIO = re.compile(r"memory_region_ops_write\s+cpu\s+\d+\s+mr\s+\S+\s+addr\s+0x(?P<addr>[0-9a-f]+)\s+value\s+0x(?P<val>[0-9a-f]+)\s+size\s+(?P<size>\d+)(?:\s+name\s+'(?P<name>[^']*)')?", re.I)


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__, file=sys.stderr)
        return 2
    path, bar0 = sys.argv[1], int(sys.argv[2], 16)
    want_kicks = 0
    if "--kicks" in sys.argv:
        want_kicks = int(sys.argv[sys.argv.index("--kicks") + 1])
    reload_addr = bar0 + 0x0C
    cfg_writes = []
    reg = []  # (addr, value, size) for writes inside BAR0
    with open(path, errors="replace") as fh:
        for line in fh:
            m = CFG.search(line)
            if m and "esb" in m.group("dev").lower():
                cfg_writes.append((int(m.group("off"), 16), int(m.group("val"), 16)))
                continue
            m = MMIO.search(line)
            if m:
                addr = int(m.group("addr"), 16)
                if bar0 <= addr < bar0 + 0x10 or (m.group("name") or "").startswith("i6300esb"):
                    reg.append((addr if addr >= bar0 else bar0 + addr, int(m.group("val"), 16), int(m.group("size"))))
    cfg_offsets = sorted({o for o, _ in cfg_writes})
    reloads = [i for i, (a, v, s) in enumerate(reg) if a == reload_addr and v == 0x100]
    unlocked = sum(1 for i in reloads if i >= 2 and reg[i - 2][:2] == (reload_addr, 0x80) and reg[i - 1][:2] == (reload_addr, 0x86))
    reload_16bit = sum(1 for i in reloads if reg[i][2] == 2)
    verdict = {
        "config_write_offsets": [hex(o) for o in cfg_offsets],
        "config_0x60_written": 0x60 in cfg_offsets,
        "config_0x68_written": 0x68 in cfg_offsets,
        "bar0_writes": len(reg),
        "reload_writes": len(reloads),
        "reload_writes_preceded_by_unlock": unlocked,
        "reload_writes_16bit": reload_16bit,
        "expected_kicks_min": want_kicks,
    }
    verdict["pass"] = bool(
        verdict["config_0x60_written"] and verdict["config_0x68_written"]
        and len(reloads) >= max(1, want_kicks)
        and unlocked == len(reloads) and reload_16bit == len(reloads)
    )
    print(json.dumps(verdict, indent=1))
    return 0 if verdict["pass"] else 1


if __name__ == "__main__":
    sys.exit(main())
