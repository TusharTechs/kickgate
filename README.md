<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/brand/logo-dark.svg">
    <img alt="Kickgate" src="docs/brand/logo-light.svg" height="64">
  </picture>
</p>

# Kickgate

**When a service on an unattended QNX box stops working, Kickgate finds out why, fixes what it can, and resets the machine only as a last resort, with the reason saved.**

A weather mast, a telecom site, a river gauge: nobody is there when a service hangs. A conventional watchdog kicker keeps kicking as long as its own thread runs, so the box can sit there broken. When the watchdog does fire, the reboot erases the evidence of why. Kickgate is a supervisor for QNX OS 8.0 that closes both gaps.

```text
$ kgctl why
Now
  All 3 supervised services are doing work.
  The hardware watchdog is being kicked.
  kgctl (pid 487451) is still running, at priority 1 since Kickgate lowered it.

This boot (1)
- Started normally (the previous reset was not the watchdog).
- sampler, uplink and writer stopped doing work at the same time. kgctl (pid 487451) was taking the CPU at
  priority 20, above them; Kickgate lowered it to priority 1 instead of restarting anything.
- sampler, uplink and writer are doing work again; nothing was restarted and the machine was not reset.
```
<sub>Real output on QNX OS 8.0 in QEMU, after a test program (`kgctl hog 20 30`) took the CPU at priority 20.</sub>

**Three ideas**

1. **Kick only on proof of progress.** The hardware watchdog is kicked only while every critical service reports, from its own work loop, a work counter that keeps advancing. A timer or a thread that is merely alive does not produce that report. (It is cooperative: an advancing counter shows the loop is running, not that its output is correct.)
2. **Find the culprit before restarting anything.** When several services stop at once, the usual reason is something above them taking the CPU. kickgated samples every thread's running time through `/proc`, names the thread responsible and lowers its priority. Restarts come only if that does not help.
3. **Reset last, and never lose the reason.** If the ladder of restarts fails, Kickgate saves the cause durably, then stops kicking, and the hardware resets the machine. The next boot reports why. After three watchdog resets in a row it stops resetting and keeps the healthy services running (degraded mode).

Why these two gaps matter, with public cases: [docs/why-this-matters.md](docs/why-this-matters.md).

> Built for the QNX Global Hackathon (November–December 2026). Runs on QNX OS 8.0 x86_64 in QEMU. Results below are functional outcomes of this software in an emulator, not QNX performance measurements.

## What it does

| When... | Kickgate |
|---|---|
| several critical services stop doing work at the same time | finds the thread taking the CPU above them (two `/proc` samples), names it, and **lowers its priority**: no restart, no reset |
| a service keeps its heartbeat thread alive but completes no work (livelock, wedge) | restarts it through `slm`, then restarts its group |
| it still makes no progress | writes the cause durably, then **stops kicking**: the hardware watchdog resets the machine |
| the machine comes back after the reset | the next boot reads the watchdog's previous-reset flag and the saved cause, and reports both (`kgctl why`) |
| the service keeps failing across reboots | after 3 consecutive watchdog resets: **degraded mode**. No more resets; healthy services keep running and only the failing one is retried, with backoff |
| the watchdog driver itself is killed | `slm` restarts `qwdtd`, which **adopts the running hardware timer** instead of stopping it, so the box stays up |
| something other than the supervisor tries to kick, disarm or impersonate | `qwdtd` accepts kicks only from the client that armed the timer; kickgated accepts only the service names in its configuration |

<!-- results:start -->

## Results

Functional outcomes of Kickgate on QNX OS 8.0 x86_64 in QEMU (TCG with `-icount`). Thresholds were committed before every run (`scenarios/`). These are not QNX performance measurements and nothing is compared with any other operating system. Full tables: `docs/results-*.md`; every run can be replayed in the Kickgate Console (`console/open.sh`).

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
**F3 fails:** the runaway job is stopped by a reset, but the recorded cause names a starved service instead of the job that held the CPU. It was first reported as a pass under a looser reading; see the corrections in `docs/results-campaign1.md`. Campaign 2 tests the fix: a culprit scan that names and demotes the job before anything is restarted.
After a hardware reset every arm rebooted into Kickgate's configuration, so the conventional kicker's "working" after a reset reflects that (campaign-1 disclosure).

### Campaign 2: 80 runs — a CPU hog above the services, and controls

| Fault | Conventional kicker at Kickgate's priority | **Kickgate** | Kickgate, culprit scan off |
|---|---|---|---|
| healthy | working 5/5; reset 0/5 | working 10/10; reset 0/10 | working 5/5; reset 0/5 |
| one service livelocks | – | working 10/10; reset 0/10 | – |
| runaway job, 30 s | working during 0/5; at end 5/5; reset 0/5 | working during 10/10; at end 10/10; reset 0/10; hog named and demoted 10/10 | working during 0/5; at end 5/5; reset 5/5 |
| runaway job that never ends | working during 0/5; at end 0/5; reset 0/5 | working during 10/10; at end 10/10; reset 0/10; hog named and demoted 10/10 | working during 0/5; at end 5/5; reset 5/5 |
| two services wedge, no hog | – | working 10/10; reset 0/10 | – |

False resets in healthy runs, all arms: **0**. Kickgate against its pre-registered rules: F2 10/10 pass, F3 10/10 pass, F3p 10/10 pass, F6 10/10 pass, H 10/10 pass.

### Driver oracle

The clean-room i6300esb driver is accepted in **30/30** runs; **20/20** frozen broken drivers are rejected (judged only from QEMU's trace and watchdog events).
Linux's in-tree driver on the same emulated device is accepted under the same spec: a calibration point from a driver we did not write (the spec was corrected once after Linux's driver was first rejected; see `docs/results-oracle1.md`).
Behaviour checks alone catch 14/20 of the broken drivers and protocol checks alone 18/20; the combination is needed to catch all of them. Several bugs (for example setting the sticky lock bit, or erasing the previous-reset flag on every kick) behave correctly in a watchdog test and are visible only in the register protocol.

<!-- results:end -->

## Components

| Path | What | Reusable on its own |
|---|---|---|
| `lib/qwdt/` | hardware watchdog backend interface + `/dev/watchdog` devctl API; backends: Intel 6300ESB (clean-room, see `lib/qwdt/PROVENANCE.md`) and a software fallback | yes |
| `drivers/qwdtd/` | `qwdtd`, a restartable resource manager serving `/dev/watchdog0` | yes |
| `lib/kgate/` | `libkgate`, two calls for a service: `kg_register()`, `kg_progress()` | yes |
| `kickgated/` | the supervisor: decision core (`ladder.c`, host-tested), culprit scan (`culprit.c`), durable records (`record.c`), daemon (`kickgated.c`) | — |
| `tools/mcp/` | **operator MCP server**: an AI assistant can ask a fleet "which stations need attention, what happened, what should I do" — read-only by design; the station decides, the AI explains | yes |
| `console/` | **Kickgate Console**: live fleet view (polls each station's kgwebd), recorded incidents replayed side by side, evidence. Static, offline, accessible | — |
| `oracle/` | **qdrv-oracle**: accepts or rejects a QNX driver for a QEMU device from QEMU's own trace and events, with a device spec and a frozen suite of 20 broken drivers; also an **MCP server** so a coding agent can check the driver it writes (`oracle/README.md`) | yes |
| `services/kgwebd/` | `kgwebd`, read-only HTTP telemetry per station: Prometheus `/metrics`, `/v1/status`, `/v1/why`, `/v1/history`, `/v1/cause`; priority 5, runs as an unprivileged user | yes |
| `lib/kgate/src/kgreport.c` | the plain-English account and the metrics, OS-independent and host-tested; shared by `kgctl` and `kgwebd` | yes |
| `tools/` | `kgctl` (`why` in plain English, `metrics`, status, history, cause, fault injection), `wdtctl`, build and SDK helper scripts | — |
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
| Security policies: a type per component (`<SLM:type>`), a policy recorded by `secpolgenerate` and enforced in secure mode; `procnto -P 30` caps unprivileged priority below the supervisor | `image/secpol/kickgate.secpol`, `image/snippets/slm.custom`, `tools/secpol-generate.sh`, `tools/build-image.sh` |
| Networking through io-sock (BSD sockets, per-connection timeouts), dropping root after `bind` (`setuid` to `qnxuser`), `SCHED_RR` at priority 5 | `services/kgwebd/kgwebd.c`: `main`, `serve` |
| Image customisation with `mkqnximage` (slm boot, system files) | `tools/build-image.sh`, `image/snippets/` |
| `/proc` process and thread inspection (`DCMD_PROC_TIDSTATUS`: per-thread priority and running time; `DCMD_PROC_MAPDEBUG_BASE`: executable name) and `SchedSet` on another process's thread | `kickgated/culprit.c`: `kg_find_culprit`, `kg_demote` |
| Fixed-priority channel (`_NTO_CHF_FIXED_PRIORITY`) and bounded messaging to other servers (`TimerTimeout` on send/reply) | `kickgated/kickgated.c`: `main`, `bound_next_call`, `slm_cmd`, `kick` |

## Build and run

- **QNX version:** QNX SDP 8.0 (QNX OS 8.0.0), target x86_64.
- **Target:** QEMU `qemu-system-x86_64 -machine pc -cpu IvyBridge -device i6300esb` (see `scripts/run-qemu.sh`).
- **Toolchain:** `qcc -Vgcc_ntox86_64` (gcc 12.2.0), `mkqnximage`.
- You need your own QNX licence and SDP 8.0 (free for non-commercial use through QNX Everywhere). Nothing from the SDP is included in this repository.

```bash
make test-host                  # decision-core unit tests, any host with a C compiler
tools/build-image.sh            # builds the binaries and the QNX image (SDP 8.0 host tools)
scripts/run-qemu.sh run/image-kg/output/disk-qemu demo
scripts/tssh.sh 'kgctl why'
console/open.sh                 # Kickgate Console: recorded incidents, no QNX licence needed
console/open.sh live 8177       # ... or live, polling a running station's kgwebd
scripts/fleet.sh start 3        # three named stations; then console/open.sh live 8177 8178 8179
scripts/fleet-demo.sh           # a runaway job, a reset loop and a killed driver, one per station
```

On Apple silicon the SDP host tools run in an x86_64 Linux container (`tools/sdp-shell.sh`, `tools/qsc-setup.sh`).

## Limits

- Everything here runs in QEMU. Nothing is claimed about hard real-time behaviour on hardware or about physical safety.
- The Intel 6300ESB exists here only as QEMU's model. Other watchdogs (Intel TCO, the Raspberry Pi 5 PM watchdog) fit the same backend interface but are **untested**.
- A program running **above** kickgated's priority (40) can starve kickgated itself; the hardware watchdog then still resets the machine, but no cause is saved. The image starts procnto with `-P 30`, its option that caps the priority unprivileged processes may use, so only root processes (and, under the security policy, only types granted it) can be configured that high.
- The culprit scan lowers the priority of the thread that used the CPU most. It does not stop the program, and it does not resolve priority inversion on a mutex; QNX mutexes provide priority inheritance for that.
- The station services and kgwebd run as an unprivileged user; qwdtd and kickgated run as root. `tools/build-image.sh secure` enforces a QNX security policy (`image/secpol/`) in which each runs under its own type with only the privileges it used. The campaigns ran without the policy.
- The watchdog backend issues PCI configuration cycles through ports 0xCF8/0xCFC and is safe only on one CPU (`lib/qwdt/PROVENANCE.md`).
- The oracle's behavioural signals come from QEMU's model; its frozen broken-driver suite makes it partially independent of the driver author, not of the emulator.

## Licence

Apache License 2.0. See [LICENSE](LICENSE).
