<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/brand/logo-dark.svg">
    <img alt="Kickgate" src="docs/brand/logo-light.svg" height="64">
  </picture>
</p>

<h3 align="center">Keeps an unattended QNX system <em>working</em>, not just alive.</h3>

<p align="center">It finds the job that is starving your services and lowers it before restarting anything.<br>If it must reset the machine, the reason survives the reboot.</p>

<p align="center">
  <img src="docs/media/compare.gif" width="900" alt="The same fault, a runaway job at priority 20, under three supervisors, replayed step by step from real runs on QNX 8.0. Left, a conventional watchdog kicker: the services stall and the watchdog is still kicked. Middle, Kickgate without its culprit scan: restarts, then a hardware reset. Right, Kickgate: the job is lowered below the services and everything resumes with nothing restarted.">
</p>
<p align="center"><sub>The same fault under three supervisors, replayed from recorded runs on QNX OS 8.0 (QEMU). <b>Left:</b> a conventional kicker keeps kicking while the station does nothing. <b>Middle:</b> restarts that cannot help, then a reset. <b>Right:</b> Kickgate lowers the job; nothing restarts.</sub></p>

<p align="center">
  <a href="console/"><b>Open the console</b></a> (offline: <code>console/open.sh</code>) ·
  <a href="#results">Results</a> ·
  <a href="docs/why-this-matters.md">Why it matters</a> ·
  <a href="#build-and-run">Build and run</a>
</p>

## The problem

Rail wayside controllers, utility substation gateways, industrial edge gateways, remote monitoring stations: QNX systems that run for months with nobody on site. They fail in two quiet ways.

- **Alive is not working.** A watchdog kicker keeps kicking as long as its own thread runs, so a station whose real work has stopped looks healthy.
- **The reset erases the reason.** When a watchdog does fire, the reboot takes the evidence with it, and someone drives out to find nothing.

## How Kickgate works

| When… | Kickgate… |
|---|---|
| a service's own work loop stops advancing its work counter (livelock, wedge, crash) | restarts it through `slm`, then its group; heartbeats alone do not count as progress |
| several services stop at once | samples every thread through `/proc`, finds the **process** taking the CPU above them (all its threads; through a server, the client it is serving), and **lowers its priority**: no restart, no reset. A process that raises its priority again is paused. Executables on a protected list (system servers, by name) are never chosen |
| restarts cannot help | saves the cause durably, then **stops kicking**: the hardware watchdog resets the machine, and the next boot reports why (`kgctl why`) |
| the fault survives reboots | after 3 watchdog resets in a row, **degraded mode**: no more resets; healthy services keep running, the failing one is retried |
| the watchdog driver itself dies | `slm` restarts `qwdtd`, which **adopts the running hardware timer**; nothing resets |
| something tries to kick the watchdog or pose as a service | `/dev/watchdog0` is root-only and only the client that armed the timer may kick it (after a driver restart, the first client to kick takes over); a service name is bound to its uid and cannot be taken from a running holder |

<p align="center"><img src="docs/media/architecture.svg" width="900" alt="Kickgate architecture: on one QNX 8.0 station, services at priorities 10 to 12 report work progress to kickgated; its supervisor thread at priority 40 kicks the watchdog driver qwdtd at priority 50 only on proof of progress, restarts services through slm, scans /proc and lowers culprits with SchedSet, and saves causes in /data. kgwebd at priority 5 serves read-only telemetry to the Kickgate Console, Prometheus and an operator MCP server."></p>

Every station serves read-only telemetry (`kgwebd`: Prometheus metrics, status, history, plain-English account). The [Kickgate Console](console/) shows a live fleet and replays recorded incidents. An [operator MCP server](tools/mcp/README.md) lets an AI assistant answer "which stations need attention, and why?" without being able to change anything: the station decides, the AI explains.

## Why QNX

- **Priority is the diagnosis.** On a strict-priority microkernel, "the services stopped" usually means "something above them is running". QNX exposes every thread's priority, state and running time through `/proc`, and `SchedSet` can lower another process's thread, so the supervisor can name and fix the cause in place.
- **Drivers and supervisors are ordinary restartable processes.** The watchdog driver is a resource manager that `slm` restarts; the new instance adopts the hardware timer that kept counting.
- **The platform enforces the rest.** The image caps unprivileged processes below the supervisor's priority (`procnto -P 30`), and a recorded security policy gives each component only the privileges it used ([image/secpol](image/secpol/README.md)).

How it differs from what exists: heartbeat supervision (systemd `WatchdogSec`, AUTOSAR WdgM alive supervision, watchdog daemons) checks that something is alive and restarts or resets. Kickgate requires work-loop progress, and when several services stall together it attributes the stall to a priority culprit and contains it before any restart; any reset it does cause leaves a durable reason.

<!-- results:start -->

## Results

Functional outcomes of Kickgate on QNX OS 8.0 x86_64 in QEMU (TCG with `-icount`). Thresholds were committed before every run (`scenarios/`). These are not QNX performance measurements and nothing is compared with any other operating system. Full tables: `docs/results-*.md`; every run can be replayed in the Kickgate Console (`console/open.sh`).

**At a glance**

- A runaway job that never stops, above every service: with a conventional watchdog kicker the station stopped working and was never reset in **5/5** runs; with Kickgate it kept working, nothing was restarted and nothing was reset in **10/10**.
- The hard cases (a multi-threaded job, a server working for a client, a job that raises its priority again, a busy-but-fair control, a fault that survives reboots): **50/50** runs meet their pre-registered rules, with and without the security policy.
- False resets in healthy runs, across every campaign that had healthy runs: **0**.
- Each cell repeats one scenario under deterministic virtual time with different injection offsets: the counts show repeatability, not independent field samples.

### Campaign 2: 80 runs — a CPU hog above the services, and controls

| Fault | Conventional kicker at Kickgate's priority | **Kickgate** | Kickgate, culprit scan off |
|---|---|---|---|
| healthy | working 5/5; reset 0/5 | working 10/10; reset 0/10 | working 5/5; reset 0/5 |
| one service livelocks | – | working 10/10; reset 0/10 | – |
| runaway job, 30 s | working during 0/5; at end 5/5; reset 0/5 | working during 10/10; at end 10/10; reset 0/10; hog named and demoted 10/10 | working during 0/5; at end 5/5; reset 5/5 |
| runaway job that never ends | working during 0/5; at end 0/5; reset 0/5 | working during 10/10; at end 10/10; reset 0/10; hog named and demoted 10/10 | working during 0/5; at end 5/5; reset 5/5 |
| two services wedge, no hog | – | working 10/10; reset 0/10 | – |

False resets in healthy runs, all arms: **0**. Kickgate against its pre-registered rules: F2 10/10 pass, F3 10/10 pass, F3p 10/10 pass, F6 10/10 pass, H 10/10 pass.

<details><summary><b>Campaigns 3 and 4: the shipped image (with and without the security policy), the culprit scan's hard cases, and the reset path</b></summary>

### Campaign 4: 50 runs, the culprit scan's hard cases and the reset path

| Fault | **Kickgate** | Kickgate with the security policy |
|---|---|---|
| three-thread runaway job | 5/5 meet the rule — pass | 5/5 meet the rule — pass |
| server hogging for a client | 5/5 meet the rule — pass | 5/5 meet the rule — pass |
| unprivileged job that re-raises its priority | 5/5 meet the rule — pass | 5/5 meet the rule — pass |
| busy but fair job (control: no scan) | 5/5 meet the rule — pass | 5/5 meet the rule — pass |
| fault that survives reboots | 5/5 meet the rule — pass | 5/5 meet the rule — pass |

Rules and per-run outcomes: `docs/results-campaign4.md`.

### Campaign 3: 60 runs, the shipped image, with and without the security policy

| Fault | **Kickgate** | Kickgate with the security policy |
|---|---|---|
| healthy | 5/5 meet the rule — pass | 5/5 meet the rule — pass |
| one service livelocks | 5/5 meet the rule — pass | 5/5 meet the rule — pass |
| runaway job, 30 s | 5/5 meet the rule — pass | 5/5 meet the rule — pass |
| watchdog driver killed | 5/5 meet the rule — pass | 5/5 meet the rule — pass |
| two services wedge, no hog | 5/5 meet the rule — pass | not tested in campaign3 (fault not injected); re-tested in campaign3b: 5/5 — pass |
| runaway job that never ends | 5/5 meet the rule — pass | 5/5 meet the rule — pass |

Rules and per-run outcomes: `docs/results-campaign3.md`.

</details>

### Campaign 1: 145 runs, the progress check

- **Livelock and wedge:** Kickgate had the station working again in 10/10 and 10/10 runs; a conventional kicker in 0/10 and 0/10, Kickgate trusting heartbeats in 0/5 and 0/5.
- **Crash, killed watchdog driver, healthy:** working in 10/10, 10/10 and 10/10 runs with no reset. False resets in healthy runs, all arms: **0**.
- **Runaway job: the rule failed (F3 0/10, read literally).** The job was stopped by a reset, but the saved cause named a starved service instead of the job. It was first reported as a pass under a looser reading; the correction is in `docs/results-campaign1.md`. Campaign 2 tests the fix.
- After a reset every arm rebooted into Kickgate's configuration, so a baseline's "working" after a reset reflects that (disclosed).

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
| A supervisor thread on a private timer channel at priority 40; the resource-manager thread serves each client at the client's priority; shared state under a priority-inheritance mutex; messages to other servers bounded with `TimerTimeout` | `kickgated/kickgated.c`: `tick_thread`, `main`, `bound_next_call`, `slm_cmd`, `kick` |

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
- The culprit scan lowers the priority of the culprit process (or pauses one that raises it again); it does not kill anything, and an operator decides what happens next. It does not resolve priority inversion on a mutex; QNX mutexes provide priority inheritance for that.
- The station services and kgwebd run as an unprivileged user; qwdtd and kickgated run as root. `tools/build-image.sh secure` enforces a QNX security policy (`image/secpol/`) in which each runs under its own type with only the privileges it used. Campaigns 1 and 2 ran without the policy; campaigns 3, 3b and 4 judge Kickgate both without it (arm B) and with it (arm S).
- The watchdog backend issues PCI configuration cycles through ports 0xCF8/0xCFC and is safe only on one CPU (`lib/qwdt/PROVENANCE.md`).
- The culprit scan runs only when **two or more** services stall together. A job that starves a single service (for example one at that service's own priority) gets the restart ladder and, if that fails, a reset whose cause names the starved service. This case is not covered by any campaign.
- The protected list matches executable names, so it can be evaded by naming a program like a system server; the security policy, not the name list, is what limits such a program.
- Each campaign cell repeats one scenario under QEMU's deterministic virtual time with different injection offsets; the counts show repeatability of these scenarios, not independent samples of field conditions.
- `kgwebd` is read-only but unauthenticated, and in the demo it listens on all interfaces with CORS on. It shows service names, pids and process names. On a real station, bind it (`-a`) to a management network.
- The culprit scan samples over a fifth of a second (configurable), and acts only if one process used at least half of that interval above the services' priority. A slow leak of CPU that never reaches that share is left to the restart ladder.
- The oracle's behavioural signals come from QEMU's model; its frozen broken-driver suite makes it partially independent of the driver author, not of the emulator.

## Licence

Apache License 2.0. See [LICENSE](LICENSE).
