# Provenance of the i6300esb backend

`lib/qwdt/src/backend_i6300esb.c` is an original, clean-room implementation written for this project in November 2026.

## Sources consulted for register behaviour
| Source | What was taken | Licence of the source |
|---|---|---|
| QEMU `hw/watchdog/wdt_i6300esb.c`, tag v11.1.3 (the device model the driver runs against) | register offsets, unlock sequence, preload units, exact-width latching of configuration registers 0x60/0x68, two-stage expiry, previous-reboot flag | GPL-2.0-or-later; read for behaviour only, no code copied |
| PCI Local Bus Specification (configuration mechanism #1, command register memory-space bit) | how to issue a configuration cycle of a given width through ports 0xCF8/0xCFC | specification |
| QNX SDP 8.0 headers and documentation on the developer's machine | API names and semantics (`pci_device_*`, `mmap_device_memory`, `mmap_device_io`, `ThreadCtl`) | QNX licence; no text copied into this repository |

The Linux driver (`drivers/watchdog/i6300esb.c`) was **not** used while writing this code.

## Similarity check
`tools/similarity-check.py` compares token 5-grams (comments, whitespace and includes removed). Run on 2026-11-21:

| Compared with | Jaccard similarity (5-grams) | Longest common token run |
|---|---|---|
| Linux `drivers/watchdog/i6300esb.c` (master, fetched 2026-11-21, not committed) | 0.0048 | 8 tokens |
| QEMU `hw/watchdog/wdt_i6300esb.c` v11.1.3 (not committed) | 0.0046 | 8 tokens |

An 8-token run corresponds to a register constant or a short declaration.

## Why the configuration registers are written with port cycles
QEMU's model latches 0x60 only on a 16-bit write and 0x68 only on an 8-bit write, and stores accesses of any other width as ordinary configuration bytes without arming the timer. The driver therefore issues exact-width configuration cycles itself. This was found during bring-up (`docs/lab-log.md`, E1) and is checked by the oracle (rule P2, mutants m08/m09).

**Limitation (multi-core).** A configuration cycle through 0xCF8/0xCFC is two port accesses. The backend disables interrupts around each pair, which keeps the pair together only on the CPU it runs on. The images in this repository boot with one CPU (`-smp 1`). On a multi-core target, every user of the 0xCF8/0xCFC pair would have to share one lock, or the backend would need a different configuration access path.
