# Kickgate

**A QNX 8.0 system that rescues itself when nobody can reach it.**

A weather mast, a telecom site, a river gauge: when a service on an unattended box stops doing its job, a conventional watchdog kicker keeps kicking as long as its own thread runs, and the box sits there broken until someone drives out. Kickgate makes every critical service *prove progress* before the hardware watchdog is kicked, climbs an escalation ladder when one stops, and leaves a record of why the machine reset that survives the reset.

> Built for the QNX Global Hackathon (November–December 2026). Runs on QNX OS 8.0 x86_64 in QEMU. Results below are functional outcomes of this software in an emulator, not QNX performance measurements.

## What it does

| When a critical service... | Kickgate |
|---|---|
| keeps its heartbeat thread alive but completes no work (livelock, wedge) | restarts it through `slm`, then restarts its group |
| still makes no progress | writes the cause durably, then **stops kicking**: the hardware watchdog resets the machine |
| comes back after the reset | the next boot reads the watchdog's previous-reset flag and the persisted cause, and records both |
| keeps failing across reboots | after 3 consecutive watchdog resets: **degraded mode** — no more resets, healthy services keep running, only the failing one is retried with backoff |
| and the watchdog driver itself is killed | `slm` restarts `qwdtd`, which **adopts the running hardware timer** instead of stopping it; the box stays up |

<!-- results:start -->

## Results

Functional outcomes of Kickgate on QNX OS 8.0 x86_64 in QEMU (TCG with `-icount`). Thresholds were committed before every run (`scenarios/`). These are not QNX performance measurements and nothing is compared with any other operating system. Full tables: `docs/results-*.md`; every run can be replayed with `replay/show.sh`.

### Campaign 1: 145 runs, one fault injected into a live station per run

| Fault | Conventional kicker | **Kickgate** | Kickgate, progress check off | Kickgate below service priority |
|---|---|---|---|---|
| healthy | working 10/10 | working 10/10 | working 5/5 | working 5/5 |
| crash | working 10/10 | working 10/10 | – | – |
| livelock | working 0/10 | working 10/10 | working 0/5 | – |
| runaway high-priority job | working 10/10; reset 10/10, cause 0/10 | working 10/10; reset 10/10, cause 10/10 | – | working 5/5; reset 5/5, cause 0/5 |
| watchdog driver killed | working 10/10 | working 10/10 | – | – |
| wedge | working 0/10 | working 10/10 | working 0/5 | – |

False resets in healthy runs, all arms: **0**. Kickgate against its pre-registered rules, read literally: F1 10/10, F2 10/10, F3 0/10, F4 10/10, F5 10/10, H 10/10.
**F3 fails:** the runaway job is stopped by a reset, but the recorded cause names a starved service instead of the job that held the CPU. It was first reported as a pass under a looser reading; see the corrections in `docs/results-campaign1.md`.

### Driver oracle

The clean-room i6300esb driver is accepted in **30/30** runs; **20/20** frozen broken drivers are rejected (judged only from QEMU's trace and watchdog events).
Linux's in-tree driver on the same emulated device is accepted under the same spec, an independent check that the spec is not tailored to our driver.
Behaviour checks alone catch 14/20 of the broken drivers and protocol checks alone 18/20; the combination is needed to catch all of them. Several bugs (for example setting the sticky lock bit, or erasing the previous-reset flag on every kick) behave correctly in a watchdog test and are visible only in the register protocol.

<!-- results:end -->

## Components

| Path | What | Reusable on its own |
|---|---|---|
| `lib/qwdt/` | hardware watchdog backend interface + `/dev/watchdog` devctl API; backends: Intel 6300ESB (clean-room, see `lib/qwdt/PROVENANCE.md`) and a software fallback | yes |
| `drivers/qwdtd/` | `qwdtd`, a restartable resource manager serving `/dev/watchdog0` | yes |
| `lib/kgate/` | `libkgate`, two calls for a service: `kg_register()`, `kg_progress()` | yes |
| `kickgated/` | the supervisor: decision core (`ladder.c`, host-tested), durable records (`record.c`), daemon (`kickgated.c`) | — |
| `oracle/` | **qdrv-oracle**: accepts or rejects a QNX driver for a QEMU device from QEMU's own trace and events, with a device spec and a frozen suite of 20 broken drivers | yes |
| `tools/` | `kgctl` (status, history, cause, fault injection), `wdtctl`, build and SDK helper scripts | — |
| `services/` | demo station services and `hbkick`, the conventional-kicker baseline | — |
| `image/` | `mkqnximage` overlay: slm configuration and files | — |
| `experiments/`, `scenarios/` | pre-registered experiments, thresholds committed before the runs | — |

## Evidence of QNX use

| QNX 8.0 mechanism | Where |
|---|---|
| PCI server client API (`pci_device_find/attach/read_ba/read_cmd/write_cmd`), `mmap_device_memory`, `mmap_device_io`, `ThreadCtl(_NTO_TCTL_IO_LEVEL)`, `InterruptDisable/Enable` around exact-width configuration cycles | `lib/qwdt/src/backend_i6300esb.c`: `esb_open`, `cfg_write`, `cfg_read`, `esb_arm`, `esb_kick` |
| Resource managers (`dispatch_create_channel`, `iofunc_*`, `secpol_resmgr_attach`, devctl, read, `close_ocb`) | `drivers/qwdtd/qwdtd.c`: `io_devctl`, `main`; `kickgated/kickgated.c`: `io_devctl`, `io_read`, `io_close_ocb` |
| Kernel-reported client identity and death (`ctp->info.pid`, close_ocb on process exit) | `kickgated/kickgated.c`: `io_devctl`, `io_close_ocb` |
| Timer pulses at a chosen priority (`pulse_attach`, `message_connect`, `SIGEV_PULSE_INIT`, `timer_create`), `SCHED_FIFO`, `mlockall` | `kickgated/kickgated.c`: `main`, `on_tick` |
| System Launch and Monitor: components, dependencies, restart, runtime control via `/dev/slm` | `image/snippets/slm.custom`; `kickgated/kickgated.c`: `slm_cmd`, `restart_group` |
| RAM-backed `/dev/shmem` (daemon state that must not survive a reboot) and durable qnx6 writes (cause that must) | `drivers/qwdtd/qwdtd.c`: `state_save`; `kickgated/record.c`: `kg_durable_write` |
| Image customisation with `mkqnximage` (slm boot, system files) | `tools/build-image.sh`, `image/snippets/` |

## Build and run

- **QNX version:** QNX SDP 8.0 (QNX OS 8.0.0), target x86_64.
- **Target:** QEMU `qemu-system-x86_64 -machine pc -cpu IvyBridge -device i6300esb` (see `scripts/run-qemu.sh`).
- **Toolchain:** `qcc -Vgcc_ntox86_64` (gcc 12.2.0), `mkqnximage`.
- You need your own QNX licence and SDP 8.0 (free for non-commercial use through QNX Everywhere). Nothing from the SDP is included in this repository.

```bash
make test-host                  # decision-core unit tests, any host with a C compiler
tools/build-image.sh            # builds the binaries and the QNX image (SDP 8.0 host tools)
scripts/run-qemu.sh run/image-kg/output/disk-qemu demo
scripts/tssh.sh 'kgctl status'
```

On Apple silicon the SDP host tools run in an x86_64 Linux container (`tools/sdp-shell.sh`, `tools/qsc-setup.sh`).

## Limits

- Everything here runs in QEMU. Nothing is claimed about hard real-time behaviour on hardware or about physical safety.
- The Intel 6300ESB exists here only as QEMU's model. Other watchdogs (Intel TCO, the Raspberry Pi 5 PM watchdog) fit the same backend interface but are **untested**.
- The oracle's behavioural signals come from QEMU's model; its frozen broken-driver suite makes it partially independent of the driver author, not of the emulator.

## Licence

Apache License 2.0. See [LICENSE](LICENSE).
