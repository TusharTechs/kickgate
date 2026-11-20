# Kickgate

A QNX 8.0 system that rescues itself when nobody can reach it.

> Work in progress for the QNX Global Hackathon (started November 21, 2026).

Kickgate makes services prove they are doing useful work before a hardware watchdog is kicked, escalates from restarting a service to resetting the machine, and keeps a record of why the machine reset that survives the reset. It includes a new QNX 8.0 driver for the Intel 6300ESB watchdog that QEMU emulates, verified by an acceptance oracle.

## Status

| Component | State |
|---|---|
| Development environment (SDP 8.0 host tools in an x86_64 container, QNX 8.0 x86_64 guest in QEMU) | in progress |
| Watchdog device bring-up experiment | not started |
| Driver, resource manager, oracle | not started |

## Requirements

- QNX Software Development Platform 8.0 with your own licence (free for non-commercial use through QNX Everywhere). Nothing from the SDP is included in this repository.
- QEMU 11.x (`qemu-system-x86_64`).
- Docker with x86_64 container support (on Apple silicon: colima with Rosetta).

## Licence

Apache License 2.0. See [LICENSE](LICENSE).
