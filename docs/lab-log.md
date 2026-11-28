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
1. Our probe crashed until its thread requested I/O privilege with `ThreadCtl(_NTO_TCTL_IO_LEVEL, _NTO_IO_LEVEL_1)`, the documented requirement for a process that accesses x86 configuration space or I/O ports (a defect in our probe, found with the SDK debugger on a core file).
2. First harness run: the watchdog never armed. The probe's `pci_device_cfg_wr8/16()` calls passed a NULL read-back pointer and the return codes were not checked; the QEMU trace showed no configuration writes at 0x60/0x68. Fixed by checking every return code.
3. With the writes succeeding, the watchdog still never expired. QEMU's i6300esb model acts on its configuration registers only for an exact-width access (16-bit at 0x60, 8-bit at 0x68) and otherwise stores the value as ordinary configuration bytes (QEMU source, v11.1.3). Our probe's first access path did not start the model's timer.
4. The probe now issues exact-width configuration cycles itself (configuration mechanism #1 ports, interrupts disabled for the two-step access) for those two registers. With this change the model reports its stage-1 expiry and QEMU pauses the guest with status `watchdog`.

## 2026-11-21 — E1 verdict (thresholds: `scenarios/e1/thresholds.toml`, committed before the runs)
Target: QNX OS 8.0.0 x86_64 in QEMU 11.1.3, TCG, `-icount shift=0,sleep=off`, `-machine pc`. Timeout configured as timer1 = timer2 = 1000 at the 1 kHz scale, i.e. a two-stage expiry of 1966 ms of virtual time. All times below are QEMU virtual time and describe our test program against the emulated device; they are not QNX performance measurements.

| Criterion | Result | Evidence |
|---|---|---|
| 1 enumeration | pass | `pci-tool`: `B000:D05:F00 8086/25ab` |
| 2 register protocol | **5/5** | every run: config writes at 0x60 and 0x68; 46 reload writes, all 16-bit, each preceded by 0x80, 0x86 (`run/e1-pause-*/trace-verdict.json`) |
| 3a no event while kicking | **5/5** | 45 kicks every 500 ms (11.4 timeout periods), no WATCHDOG event |
| 3b one event after kicks stop | **5/5** | exactly one WATCHDOG event per run; each run's 100 ms-resolution bracket for the expiry overlaps the window 1966–2949 ms after the last kick (run 2's bracket, 1870–1980 ms, overlaps it only at its upper end, so containment is not shown at this resolution) |
| 4 reset + record (E1) | **0/5** | guest rebooted and the device previous-reboot flag was set in 5/5, but our first record procedure (write, fsync, rename) did not leave the record in place in 5/5 |
| 4 reset + record (E1b) | **5/5** | same thresholds; our record procedure now also fsyncs the directory and calls `sync()` after the rename; record intact and previous-reboot flag set in 5/5 |

Decision: criteria 1–3 pass, so the kill rule does not fire. **Kickgate proceeds.** Results: `results/e1.json` (E1, including the 0/5), `results/e1b.json` (E1b).

Corrections made while analysing (disclosed):
- The first summary measured expiry from the "kicks stopped" line, which is printed after the record write (2–52 ms later). The threshold is defined from the last kick; re-measured from the last kick, run 2 moved from a bracket that excluded the configured expiry to one that contains it. No run data changed.
- The QMP logger lost its connection across a guest reset; it now reconnects, and reset runs detect the reboot from the serial console as the threshold defines.

Lessons that carry into Kickgate:
1. Kickgate's record procedure is: write a temporary file, fsync, rename, fsync the directory, commit the filesystem. E1b checked this procedure end to end across a watchdog reset.
2. Exact-width configuration cycles are required for this device model; the driver keeps a library-path mode so the oracle can show the difference.

## 2026-11-21 — Kickgate core on QNX 8.0 (development runs, not the pre-registered campaign)
Image: `tools/build-image.sh` (mkqnximage `--slm=yes` + `image/snippets`). slm starts qwdtd (i6300esb backend), kickgated (priority 40), and three station services (sampler, uplink, writer; priorities 10–12). QEMU `-action watchdog=reset`, TCG without icount. Single runs; counts and the pre-registered campaign come later.

| Scenario | Observed |
|---|---|
| transient livelock in uplink | stalled past its 3 s window → slm restart → new instance registers and completes work → `recovered` |
| sticky livelock (cleared only by reboot) | restart-service ×2 → restart-group → cause written → stop-kicking → hardware reset → next boot reports `previous_reset: watchdog` with the full cause → `stable` after 60 s |
| SIGKILL qwdtd | slm restarts it; the new instance adopts the running timer (`adopted: 1`); kickgated keeps kicking; no reset |
| SIGKILL kickgated | slm restarts it; recognised as a daemon restart within the same boot, not a new boot; no reset |
| persistent livelock (survives reboot) | three consecutive watchdog resets, then boot 4 enters degraded mode: no further resets; only uplink is retried with growing gaps (3.5, 6, 12.5, 24 s); sampler and writer keep running with unchanged pids |

Defects found and fixed while doing this:
1. Ladder never escalated past rung 1: a restarted instance's registration counted as recovery. Recovery now requires work completed after the last action (regression tests added).
2. kickgated had a stateful slm dependency on qwdtd, so killing the driver also stopped the supervisor; now stateless.
3. slm restarts a failed component within its configured recovery budget (`slm -R`, see its usage text). If the watchdog driver keeps dying beyond that budget, nothing is left to kick the watchdog and the hardware resets the machine, which is the intended last resort; kickgated now records `watchdog-driver-unavailable` as the cause before that can happen.
4. Degraded mode restarted the whole group repeatedly; it now retries only the failing service with exponential backoff (cap 60 s).

## 2026-11-21 — qdrv-oracle checked against an independent reference (before the oracle1 matrix)
Linux's in-tree `i6300esb` driver (Alpine Linux virt 3.24.4 live ISO, SHA-256 verified, not committed) was run on the same QEMU device with busybox `watchdog -T 4 -t 1`, then killed without the magic close. The oracle judged it from QEMU's trace and events only.

- Behaviour: one WATCHDOG event; programmed two-stage timeout derived from the trace (4027 ms); expiry observed 3980–4090 ms after the last kick — inside the rule window.
- Protocol, first pass: **rejected** under two rules — and in both cases the spec, not Linux, was wrong:
  1. P3 rejected the reload value 0x300. Kick (0x100) and clear-previous-reboot-flag (0x200) are independent bits; Linux sets both when it starts the timer. The rule now rejects undefined bits and clearing the flag more than once per enable period (which would erase the evidence of a watchdog reset on every kick — the actual hazard, mutant m12).
  2. P5 assumed preload registers are forgotten on disable. They persist; Linux preloads at probe, disables, and enables later. The rule now requires both timers to have been preloaded before the first enable.
- After the correction the Linux driver is **accepted**, as are the E1 probe traces. The frozen mutation suite was not changed. The correction was made before any mutant was judged (`results/oracle1-linux-reference.json`).
