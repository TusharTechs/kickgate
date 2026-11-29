<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/brand/logo-dark.svg">
    <img alt="Kickgate" src="docs/brand/logo-light.svg" height="64">
  </picture>
</p>

<h3 align="center">Keeps an unattended QNX system <em>working</em>, not just alive.</h3>

<p align="center">A watchdog supervisor for QNX OS 8.0. It kicks the hardware watchdog only on proof of real work,<br>finds the job that is starving your services and lowers it before restarting anything,<br>and when a reset is the only option, it saves the reason first so the next boot can explain it.</p>

<p align="center">
  <a href="https://youtu.be/FsZJ-yd2kOU"><img alt="Demo video, 2 minutes 46 seconds, on YouTube" src="https://img.shields.io/badge/Demo%20video-2%3A46-E5484D?style=for-the-badge&labelColor=13212F&logo=youtube&logoColor=white"></a>
  <a href="https://kickgate.vercel.app/#replay/1/F3p/compare"><img alt="Live demo: the Kickgate Console" src="https://img.shields.io/badge/Live%20demo-open-2F80ED?style=for-the-badge&labelColor=13212F&logo=vercel&logoColor=white"></a>
  <a href="#evidence-of-qnx-use"><img alt="Runs on QNX OS 8.0" src="https://img.shields.io/badge/QNX%20OS-8.0-19B39A?style=for-the-badge&labelColor=13212F"></a>
  <a href="#results"><img alt="Evaluation: 340 pre-registered runs" src="https://img.shields.io/badge/Evaluation-340%20pre--registered%20runs-2F80ED?style=for-the-badge&labelColor=13212F"></a>
  <a href=".github/workflows/ci.yml"><img alt="Tests: 2,839 checks in CI" src="https://img.shields.io/badge/Tests-2%2C839%20checks-3FA66B?style=for-the-badge&labelColor=13212F&logo=githubactions&logoColor=white"></a>
  <a href="docs/results-oracle1.md"><img alt="Driver oracle: 20 of 20 broken drivers caught" src="https://img.shields.io/badge/Driver%20oracle-20%2F20%20broken%20drivers%20caught-F5A623?style=for-the-badge&labelColor=13212F"></a>
  <a href="tools/mcp/README.md"><img alt="Two MCP servers" src="https://img.shields.io/badge/MCP-2%20servers-8B5CF6?style=for-the-badge&labelColor=13212F&logo=modelcontextprotocol&logoColor=white"></a>
  <a href="LICENSE"><img alt="License: Apache-2.0" src="https://img.shields.io/badge/License-Apache--2.0-3FA66B?style=for-the-badge&labelColor=13212F"></a>
</p>

<p align="center">
  <a href="https://youtu.be/FsZJ-yd2kOU"><img src="docs/media/video-thumbnail.png" width="760" alt="Watch the Kickgate demo video on YouTube: the same fault under three watchdogs. A conventional kicker ends dead, restart-then-reset ends in a reset, Kickgate keeps working."></a><br>
  <sub>▶ <a href="https://youtu.be/FsZJ-yd2kOU"><b>Watch the demo (2:46)</b></a>: the whole project in under three minutes, recorded on QNX OS 8.0 · <a href="https://kickgate.vercel.app/#replay/1/F3p/compare"><b>Open the live console</b></a></sub>
</p>

## Links

| What | Where |
|---|---|
| Demo video | [youtu.be/FsZJ-yd2kOU](https://youtu.be/FsZJ-yd2kOU) (2:46, English captions) |
| Live Kickgate Console | **[kickgate.vercel.app](https://kickgate.vercel.app/#replay/1/F3p/compare)**: the recorded QNX runs replayed side by side, plus the [evidence](https://kickgate.vercel.app/#evidence); nothing to install (offline copy: [`console/`](console/)) |
| Results | [summary](#results) · per campaign: [1](docs/results-campaign1.md), [2](docs/results-campaign2.md), [3](docs/results-campaign3.md), [3b](docs/results-campaign3b.md), [4](docs/results-campaign4.md), [oracle](docs/results-oracle1.md) · raw verdicts: [`results/`](results/) |
| Pre-registered thresholds | [`scenarios/`](scenarios/): committed before each campaign ran, with disclosures |
| Architecture | [diagram and how it works](#how-it-works) |
| Evidence of QNX use | [every QNX 8.0 mechanism, with the function that uses it](#evidence-of-qnx-use) |
| Run it yourself | [any computer, no licence](#a-any-computer-no-qnx-licence-2-minutes) · [full system on QNX in QEMU](#b-the-full-system-on-qnx-os-80-in-qemu) |
| Why it matters | [operators, failure modes and public incidents](docs/why-this-matters.md) |
| Security policy | [least-privilege QNX secpol, recorded and enforced](image/secpol/README.md) |
| Driver oracle | [qdrv-oracle and its MCP server for coding agents](oracle/README.md) |
| Operator MCP server | [an AI assistant explains the fleet, read-only](tools/mcp/README.md) |
| Clean-room driver | [provenance of the Intel 6300ESB backend](lib/qwdt/PROVENANCE.md) |
| Lab log | [bring-up, findings and fixes, in order](docs/lab-log.md) |
| Video source | [every scene generated from code](tools/video/README.md) |
| Licence | [Apache-2.0](LICENSE) |

**340** pre-registered runs on QNX OS 8.0 · **0** false resets in healthy runs · **50/50** hard-case runs meet their rules · **20/20** broken drivers caught by the oracle · **2,839** host test checks, sanitized and fuzzed in CI

## The problem

Rail wayside controllers, utility substation gateways, industrial edge gateways, remote monitoring stations: QNX systems that run for months with nobody on site. They fail in two quiet ways.

- **Alive is not working.** A watchdog kicker keeps kicking as long as its own thread runs, so a station whose real work has stopped looks healthy.
- **The reset erases the reason.** When a watchdog does fire, the reboot takes the evidence with it, and someone drives out to find nothing.

<p align="center">
  <img src="docs/media/compare.gif" width="900" alt="The same fault, a runaway job at priority 20, under three supervisors, replayed step by step from real runs on QNX 8.0. Left, a conventional watchdog kicker: the services stall and the watchdog is still kicked. Middle, Kickgate without its culprit scan: restarts, then a hardware reset. Right, Kickgate: the job is lowered below the services and everything resumes with nothing restarted.">
</p>
<p align="center"><sub>The same fault under three supervisors, replayed in the Kickgate Console from recorded runs on QNX OS 8.0 (QEMU). <b>Left:</b> a conventional kicker keeps kicking while the station does nothing. <b>Middle:</b> restarts that cannot help, then a reset. <b>Right:</b> Kickgate lowers the job; nothing restarts.</sub></p>

## How it stands out

| | Conventional kicker | Heartbeat supervision<br><sub>e.g. systemd <code>WatchdogSec</code>, AUTOSAR WdgM alive supervision, watchdog daemons</sub> | **Kickgate** |
|---|---|---|---|
| What counts as healthy | the kicker's own thread runs | each service sends a heartbeat | each service's **work loop advances its work counter** |
| A service livelocks (spins, still alive) | not noticed | not noticed when the heartbeat comes from a timer or another thread | caught and restarted (campaign 1: 10/10) |
| A runaway job above the services | not noticed; the watchdog stays kicked (campaign 2: station dead 5/5, never reset) | the starved services are restarted, which cannot help, then the machine resets (our ablation: reset 5/5) | the job is **found through `/proc` and lowered**; nothing restarts, nothing resets (10/10) |
| The job raises its priority again | — | — | **paused** (campaign 4: 10/10) |
| The watchdog driver dies | the timer expires: reset | the timer expires: reset | `slm` restarts the driver, which **adopts the running timer**; no reset (10/10) |
| A reset happens | the reason is lost | whatever logs survived | the **cause is saved durably before** the reset; `kgctl why` explains it after the reboot |
| The fault survives reboots | not noticed (no reset) | reset loop | **degraded mode** after 3 resets in a row: the station stays up (10/10) |
| Explaining it to a human | — | logs | plain English (`kgctl why`), Prometheus, the Kickgate Console, and a read-only MCP server for AI assistants |

The Kickgate column links to evidence: every count is a pre-registered run on QNX OS 8.0 in QEMU ([Results](#results)). The other two columns describe the mechanisms in general; our measured baselines are the conventional kicker (`services/hbkick`) and Kickgate with its culprit scan off.

## How it works

<p align="center"><img src="docs/media/architecture.svg" width="900" alt="Kickgate architecture: on one QNX 8.0 station, services at priorities 10 to 12 report work progress to kickgated; its supervisor thread at priority 40 kicks the watchdog driver qwdtd at priority 50 only on proof of progress, restarts services through slm, scans /proc and lowers culprits with SchedSet, and saves causes in /data. kgwebd at priority 5 serves read-only telemetry to the Kickgate Console, Prometheus and an operator MCP server."></p>

What the image does as soon as it boots (`tools/build-image.sh`):

| When… | Kickgate… |
|---|---|
| a service's own work loop stops advancing its work counter (livelock, wedge, crash) | restarts it through `slm`, then its group; heartbeats alone do not count as progress |
| several services stop at once | samples every thread through `/proc`, finds the **process** taking the CPU above them (all its threads; through a server, the client it is serving), and **lowers its priority**: no restart, no reset. A process that raises its priority again is paused. Executables on a protected list (system servers, by name) are never chosen |
| restarts cannot help | saves the cause durably, then **stops kicking**: the hardware watchdog resets the machine, and the next boot reports why (`kgctl why`) |
| the fault survives reboots | after 3 watchdog resets in a row, **degraded mode**: no more resets; healthy services keep running, the failing one is retried |
| the watchdog driver itself dies | `slm` restarts `qwdtd`, which **adopts the running hardware timer**; nothing resets |
| something tries to kick the watchdog or pose as a service | `/dev/watchdog0` is root-only and only the client that armed the timer may kick it (after a driver restart, the first client to kick takes over); a service name is bound to its uid and cannot be taken from a running holder |

Also included:

- **Two calls to adopt it.** A service links `libkgate` and calls `kg_register()` once and `kg_progress()` in its work loop.
- **Telemetry on every station.** `kgwebd` is read-only HTTP at priority 5, running as an unprivileged user. It serves Prometheus `/metrics` (18 metric families), `/v1/status`, `/v1/why`, `/v1/history` and `/v1/cause`.
- **Kickgate Console.** It shows a live fleet, replays recorded incidents side by side and steps through the evidence. It is static and works offline, with no build step and no dependencies. It is keyboard accessible, with deep links and a kiosk mode for a control-room screen.
- **Operator MCP server** ([`tools/mcp`](tools/mcp/README.md)). An AI assistant can answer "which stations need attention, and why?" but cannot change anything: the station decides, the AI explains.
- **qdrv-oracle** ([`oracle`](oracle/README.md)) accepts or rejects a QNX driver for a QEMU device from the emulator's own trace, never from the driver's code. It comes with a frozen suite of 20 broken drivers and an MCP server, so a coding agent can check a driver it writes against something it did not write.
- **A secure build.** `tools/build-image.sh secure` enforces a least-privilege QNX security policy, and `procnto -P 30` keeps every unprivileged process below the supervisor.

## Why QNX

- **Priority is the diagnosis.** On a strict-priority microkernel, "the services stopped" usually means "something above them is running". QNX exposes every thread's priority, state and running time through `/proc`, and `SchedSet` can lower another process's thread, so the supervisor can name and fix the cause in place.
- **Drivers and supervisors are ordinary restartable processes.** The watchdog driver is a resource manager that `slm` restarts; the new instance adopts the hardware timer that kept counting.
- **The platform enforces the rest.** The image caps unprivileged processes below the supervisor's priority (`procnto -P 30`), and a recorded security policy gives each component only the privileges it used ([image/secpol](image/secpol/README.md)).

## Engineering highlights

- **The supervisor cannot be starved by what it supervises.** Its decisions run on a dedicated thread at priority 40, driven by a timer pulse on a private channel. The resource-manager thread serves each client at that client's priority, and shared state sits under a priority-inheritance mutex. Every message to another server is bounded with `TimerTimeout`, and memory is locked with `mlockall`.
- **The culprit decision is a pure function.** `kickgated/culprit_pick.c` is kept apart from the `/proc` sampling, so the hard cases are unit-tested (19 checks) and fuzzed off-target: a multi-threaded process, a server working for a client (found as the REPLY-blocked client at the same priority), protected names, and a job that re-raises its priority.
- **The escalation ladder is a pure state machine** (`kickgated/ladder.c`). It is host-tested with 2,770 checks and fuzzed for five safety properties, among them: a reset decision is never taken back, and degraded mode never stops kicking.
- **A clean-room watchdog driver.** It is written from the datasheet and the QEMU model, issues exact-width configuration cycles because the model acts only on those, and is documented in [PROVENANCE.md](lib/qwdt/PROVENANCE.md), with a similarity check against the Linux driver (`tools/similarity-check.py`).
- **A security policy recorded from behaviour.** `secpolgenerate` recorded each component's privileges while we exercised it (`tools/secpol-generate.sh`), and the policy is enforced in secure mode. Campaigns 3, 3b and 4 judge every fault both without the policy and with it.
- **Evidence discipline.** Thresholds are committed before each campaign runs, and outcomes are measured independently of `kickgated`: shared-memory work counters, the serial boot count and the cause file. A rule we failed is reported as failed, with the fix tested in the next campaign (campaign 1, F3). A cell the harness never injected is reported as *not tested*, then re-tested (campaign 3b).
- **The oracle is calibrated from outside.** Linux's in-tree driver, which we did not write, is accepted under the same spec, and the 20 frozen broken drivers show what each rule catches.
- **Quality gates in CI.** Every build uses `-Wall -Wextra -Werror`; CI builds the host tests with both gcc and clang. CI runs the tests again under ASan and UBSan, runs libFuzzer, runs the clang static analyzer on the OS-independent code, and runs shellcheck on every script. Outside CI, because it needs the SDP, GCC's `-fanalyzer` checks everything that runs on QNX (`make analyze`).
- **Reusable on its own:** `lib/qwdt` (watchdog backend API and `/dev/watchdog` devctl API), `qwdtd`, `libkgate`, `kgreport`, `kgwebd`, qdrv-oracle and both MCP servers.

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

## Run it locally

### A. Any computer, no QNX licence (2 minutes)

You need git and a browser. For the tests you also need a C compiler (`cc`, `gcc` or `clang`), `make` and Python 3.11 or newer. On Windows, use WSL2 (Ubuntu), or just open the console file.

```bash
git clone https://github.com/TusharTechs/kickgate.git
cd kickgate
```

**1. The Kickgate Console.** It replays recorded incidents from the QNX runs, side by side, and shows the evidence.

```bash
console/open.sh
```

Or open `console/index.html` directly in any modern browser (on Windows, double-click it). Nothing to install, no network needed. The same page is hosted at [kickgate.vercel.app](https://kickgate.vercel.app).

**2. The tests CI runs.** The decision core, the reports, the culprit picker and both MCP servers:

```bash
make test-host
```

The same tests under AddressSanitizer and UndefinedBehaviorSanitizer:

```bash
make test-sanitize
```

Seeded random inputs under the sanitizers (`make fuzz` uses libFuzzer with clang on Linux):

```bash
make fuzz-smoke
```

**3. The MCP servers in your own AI assistant.** Add them to any MCP client's configuration (standard library only, Python 3.11+):

```json
{
  "kickgate":        { "command": "python3", "args": ["/path/to/kickgate/tools/mcp/kickgate_mcp.py"],
                       "env": { "KICKGATE_STATIONS": "http://127.0.0.1:8177" } },
  "qdrv-oracle":     { "command": "python3", "args": ["/path/to/kickgate/oracle/mcp_server.py"] }
}
```

The oracle server works without QNX: ask it for the device spec or to explain a rule. The operator server needs a running station (path B).

### B. The full system on QNX OS 8.0 in QEMU

You need your own QNX licence and QNX SDP 8.0. Both are free for non-commercial use through QNX Everywhere, with a myQNX account. Nothing from the SDP is included in this repository. The SDP host tools run in an x86_64 Linux container on every host (`tools/docker/Dockerfile`, which contains no QNX software), so the steps are the same everywhere.

| Host | Container runtime | QEMU |
|---|---|---|
| Linux x86_64 | Docker Engine | `sudo apt install qemu-system-x86` |
| macOS, Apple silicon | colima with Rosetta (`colima start --vm-type vz --vz-rosetta`) or Docker Desktop | `brew install qemu` |
| macOS, Intel | Docker Desktop or colima | `brew install qemu` |
| Windows 10/11 | WSL2 (Ubuntu) with Docker Desktop's WSL integration; run every step inside WSL2 | `sudo apt install qemu-system-x86` inside WSL2 |

**1. Install QNX SDP 8.0** into `~/qnx800` (or set `QNX_SDP`). Download the QNX Software Center Linux installer from myQNX, extract it, then:

```bash
tools/qsc-shell.sh install <extracted-installer-dir>
```

That runs the installer, where you accept the EULA. Next, activate your licence and install the SDP (you type your password and key at the prompts; neither is stored):

```bash
tools/qsc-setup.sh
```

On a Linux host you can use the QNX Software Center directly instead.

**2. Build** the binaries and the QNX image:

```bash
tools/build-image.sh
```

Add `secure` to enforce the security policy: `tools/build-image.sh secure`.

**3. Boot a station.** Leave this running; `WDT_ACTION=reset` lets the emulated watchdog reset the machine:

```bash
WDT_ACTION=reset scripts/run-qemu.sh run/image-kg/output/disk-qemu demo
```

**4. Talk to it,** from a second terminal:

```bash
scripts/tssh.sh 'kgctl status'
```

Start a runaway job at priority 20 for 60 seconds, then read what Kickgate did:

```bash
scripts/tssh.sh 'nohup kgctl hog 20 60 >/dev/null 2>&1 &'
```

```bash
scripts/tssh.sh 'kgctl why'
```

Watch it live in the console:

```bash
console/open.sh live 8177
```

Prometheus metrics:

```bash
curl -s http://127.0.0.1:8177/metrics
```

Other faults: `kgctl inject <svc> livelock|wedge|crash`, `kgctl fault <svc> livelock sticky|persistent`, `kgctl crashloop <svc> <n>`, `slay qwdtd`.

**5. A fleet.** Three named stations, then one fault per station: a runaway job, a reset loop, and a killed driver:

```bash
scripts/fleet.sh start 3
```

```bash
console/open.sh live 8177 8178 8179
```

```bash
scripts/fleet-demo.sh
```

When you're done:

```bash
scripts/fleet.sh stop
```

**6. Reproduce a campaign** from its pre-registered matrix, judge it against its thresholds, and rebuild the console's recorded data. Campaigns 3, 3b and 4 also run every fault under the security policy, from a secure image kept at `run/image-secure/disk-qemu`. Build that image first, then the default one:

```bash
tools/build-image.sh secure && mkdir -p run/image-secure && cp run/image-kg/output/disk-qemu run/image-secure/
```

```bash
tools/build-image.sh
```

Then run, judge and replay:

```bash
python3 experiments/campaign/run-campaign.py campaign4 --parallel 4
```

```bash
python3 experiments/campaign/summarize.py campaign4
```

```bash
python3 tools/make-replay.py campaign1 campaign2 campaign3 campaign3b campaign4
```

## Project structure

```
kickgate/
├── kickgated/            the supervisor: tick thread, escalation ladder (ladder.c),
│                         culprit scan (culprit.c, culprit_pick.c), durable records (record.c)
├── drivers/qwdtd/        restartable resource manager serving /dev/watchdog0
├── lib/
│   ├── qwdt/             watchdog backend API: clean-room Intel 6300ESB, software fallback
│   └── kgate/            libkgate (kg_register, kg_progress) and kgreport (plain English, metrics)
├── services/
│   ├── kgwebd/           read-only HTTP telemetry: /metrics, /v1/status, /v1/why, /v1/history, /v1/cause
│   ├── station/          the demo station's services: sampler, uplink, writer
│   ├── demo-load/        loads for the fleet demo (logpack, confd, confq)
│   └── hbkick/           the conventional-kicker baseline
├── image/                mkqnximage overlay: slm configuration, kickgate.conf, security policy
├── console/              Kickgate Console: static, offline, recorded data in data.js
├── oracle/               qdrv-oracle: device spec, 20 frozen broken drivers, MCP server
├── tools/
│   ├── kgctl/, wdtctl/   command-line tools that run on QNX
│   ├── mcp/              operator MCP server
│   ├── build-image.sh    build the binaries and the image (secure: enforce the policy)
│   ├── sdp-shell.sh, qsc-*.sh, docker/   SDP 8.0 host tools in an x86_64 container
│   ├── secpol-generate.sh                record the security policy
│   ├── make-replay.py, render-results.py console data and this README's results
│   ├── similarity-check.py               clean-room check against the Linux driver
│   ├── brand/            logo and social card generator
│   └── video/            the demo video, as code (Remotion, Kokoro, numpy)
├── experiments/          harnesses: e1 (watchdog bring-up), campaign, oracle
├── scenarios/            pre-registered thresholds and disclosures, per campaign
├── results/              raw verdicts, as JSON
├── tests/
│   ├── host/             unit tests: ladder, reports, culprit picker, both MCP servers
│   ├── fuzz/             libFuzzer targets and a standalone driver
│   └── target/           on-target fault-injection script
├── scripts/              QEMU runner, ssh helper, fleet
└── docs/                 results per campaign, lab log, why it matters, brand, media
```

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

## AI tools and technologies used

| | |
|---|---|
| AI in the product | Two Model Context Protocol (MCP) servers in standard-library Python. The operator server lets an AI assistant explain a fleet, read-only; the oracle server gives a coding agent an independent verdict on a QNX driver it writes. No model runs on the station, and no recovery decision depends on one. |
| AI in the making | Anthropic's Claude as a coding and review assistant, directed and checked by the author. Every result above comes from runs on QNX, judged against thresholds committed in advance. |
| AI in the video | Kokoro (open-weights text-to-speech, Apache-2.0) for the narration. The music and sound effects are original, synthesized with numpy, and the scenes are rendered with Remotion. |
| Platform | QNX SDP 8.0 (QNX OS 8.0.0, `qcc` / gcc 12, `mkqnximage`, `slm`, secpol), QEMU 11 (TCG with `-icount`, the i6300esb model, trace events, QMP) |
| Languages | C11 on the target; Python 3.11 for the oracle, the MCP servers and the experiment tools; HTML, CSS and plain JavaScript for the console |
| Quality | GitHub Actions, gcc and clang, ASan and UBSan, libFuzzer, the clang static analyzer, GCC `-fanalyzer`, shellcheck |
| Interfaces | Prometheus text format, JSON over HTTP, MCP over stdio |

## Licence

Apache License 2.0. See [LICENSE](LICENSE). The console font, Space Grotesk, is under the SIL Open Font License (`console/fonts/OFL.txt`).
