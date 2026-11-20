# Lab log

Environment bring-up and experiment results, newest last. Times are local (IST).

## 2026-11-21 — host preparation
- Host: Apple M5, 16 GB, macOS 26.6 (arm64).
- QEMU 11.1.3 installed (Homebrew). `qemu-system-x86_64 -device help` lists `i6300esb` (bus PCI), `ib700` (ISA) and `pcie-pci-bridge`; `-trace help` lists the `pci_cfg_*` and `memory_region_ops_*` events.
- colima 0.10.3 started (vz, Rosetta). An `ubuntu:24.04` container with `--platform linux/amd64` reports `x86_64`.
- QNX SDP 8.0 non-commercial licence issued to the developer. SDP installation pending.

| Gate | Description | Result |
|---|---|---|
| S1 | container sources `qnxsdp-env.sh` | pass |
| S2 | `qcc` builds x86_64 hello | pass (gcc 12.2.0, `gcc_ntox86_64`) |
| S3 | QNX 8.0 x86_64 image boots under TCG | pass (`mkqnximage --type=qemu --arch=x86_64`, `-machine pc -cpu IvyBridge`, IDE disk) |
| S4 | ssh into guest | pass (key-based root login via `--ssh-ident`) |
| S5 | `pci-tool` lists 8086:25ab | pass: `B000:D05:F00 8086/25ab Intel Corporation, 6300ESB Watchdog Timer` on `-machine pc` |
| E1 | watchdog bring-up experiment | see below |

## 2026-11-21 — SDP installation
- QNX Software Center 2.0.4 (Linux host build) installed into `~/qnx` and run inside the x86_64 container; licence activated by the developer; baseline `com.qnx.qnx800` installed into `~/qnx800` (3.6 GB). Target kernel reports `QNX kickgate 8.0.0`.

## 2026-11-21 — E1 bring-up findings
1. Configuration-space access from a client process faulted in `pci_device_read_ba()` until the thread requested I/O privilege (`ThreadCtl(_NTO_TCTL_IO_LEVEL, _NTO_IO_LEVEL_1)`): on x86 the PCI library performs configuration cycles through I/O ports with interrupts disabled.
2. First harness run: the watchdog never armed. The probe's `pci_device_cfg_wr8/16()` calls passed a NULL read-back pointer and the return codes were not checked; the QEMU trace showed no configuration writes at 0x60/0x68. Fixed by checking every return code.
3. With the writes succeeding, the watchdog still never expired. A QEMU I/O-port trace showed why: the x86 PCI library issues these writes as **32-bit** accesses on the configuration data port (`addr 0xcfc … size 4`). QEMU's i6300esb model only acts on an exact-width access (16-bit at 0x60, 8-bit at 0x68) and otherwise stores the value as ordinary configuration bytes, so the timer is never started. Real 6300ESB hardware decodes byte enables, so this is a model strictness, not a QNX defect.
4. The probe now issues exact-width configuration cycles (configuration mechanism #1 ports, interrupts disabled for the two-step access) for those two registers; `WDT_CFG_ACCESS=libpci` keeps the library path for comparison. With this change the model reports its stage-1 expiry and QEMU pauses the guest with status `watchdog`.
