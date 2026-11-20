# Lab log

Environment bring-up and experiment results, newest last. Times are local (IST).

## 2026-11-21 — host preparation
- Host: Apple M5, 16 GB, macOS 26.6 (arm64).
- QEMU 11.1.3 installed (Homebrew). `qemu-system-x86_64 -device help` lists `i6300esb` (bus PCI), `ib700` (ISA) and `pcie-pci-bridge`; `-trace help` lists the `pci_cfg_*` and `memory_region_ops_*` events.
- colima 0.10.3 started (vz, Rosetta). An `ubuntu:24.04` container with `--platform linux/amd64` reports `x86_64`.
- QNX SDP 8.0 non-commercial licence issued to the developer. SDP installation pending.

| Gate | Description | Result |
|---|---|---|
| S1 | container sources `qnxsdp-env.sh` | pending |
| S2 | `qcc` builds x86_64 hello | pending |
| S3 | QNX 8.0 x86_64 image boots under TCG | pending |
| S4 | ssh into guest | pending |
| S5 | `pci-tool` lists 8086:25ab | pending |
| E1 | watchdog bring-up experiment | pending |
