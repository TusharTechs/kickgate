# Security policy

`tools/build-image.sh secure` builds an image that enforces `kickgate.secpol` with QNX security policies in secure mode. Every process runs under a type, and a type can do only what the policy grants.

| Type | Process | What the policy grants it (and nothing else) |
|---|---|---|
| `kg_qwdtd_t` | watchdog driver | port I/O, **only the watchdog's own 4 KiB register page** (`mem_phys`), the `/dev/watchdog0` path, priority up to 50 |
| `kg_kickgated_t` | supervisor | the `/dev/kickgate` path, memory locking, process queries for the culprit scan, connections to `qwdtd` and slm, slm control, priority up to 40 |
| `kg_kgwebd_t` | telemetry | runs as non-root, may switch only to uid/gid 1000, may connect only to kickgated and the network stack |
| `kg_station_t` | station services | run as non-root (uid 1000), may connect only to kickgated |

On every image, the kernel (`procnto -P 30`) also refuses priority 30 or above to any unprivileged process, so no ordinary program can take the CPU from kickgated (40) or the watchdog driver (50). Under the policy, root processes need an explicit `priority` grant too.

## How the policy was made

`tools/secpol-generate.sh` reproduces it. It builds an image with `--secpol=open`, where everything is allowed and QNX's `secpolgenerate` records every privilege each type uses. It then boots the image, exercises every Kickgate path, and saves the recorded policy:

- the culprit scan and demotion;
- a crash restart, service and group restarts, and a stop-kicking decision;
- a killed and restarted watchdog driver;
- every kgwebd endpoint.

Run the script again after changing what a component does. `secpolused.custom` (in `image/snippets/`) declares the priorities that must exist above the `-P 30` cap.

## Checked in secure mode (QEMU)

- All components start, and the station works.
- The CPU hog is found and demoted with nothing restarted.
- A killed watchdog driver is restarted by slm and adopts the running timer.
- A crashed service is restarted.
- An unprivileged process asking for priority 45 is refused.

The campaigns in `results/` ran without a policy.
