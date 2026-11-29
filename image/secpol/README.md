# Security policy

`tools/build-image.sh secure` builds an image that enforces `kickgate.secpol` with QNX security policies in secure mode. Every process runs under a type, and a type can do only what the policy grants.

| Type | Process | What the policy grants it (and nothing else) |
|---|---|---|
| `kg_qwdtd_t` | watchdog driver | port I/O, **only the watchdog's own 4 KiB register page** (`mem_phys`), the `/dev/watchdog0` path, priority up to 50 |
| `kg_kickgated_t` | supervisor | the `/dev/kickgate` path, memory locking, process queries for the culprit scan, connections to `qwdtd` and slm, slm control, priority up to 40 |
| `kg_kgwebd_t` | telemetry | runs as non-root, may switch only to uid/gid 1000, may connect only to kickgated and the network stack |
| `kg_station_t` | station services | run as non-root (uid 1000), may connect only to kickgated |

Every image also starts procnto with `-P 30`, its option that caps the priority unprivileged processes may use, below kickgated (40) and the watchdog driver (50). Under the policy, root processes too must be granted `priority` to run above that.

## How the policy was made

`tools/secpol-generate.sh` reproduces it. It builds an image with `--secpol=open`, where everything is allowed and QNX's `secpolgenerate` records every privilege each type uses. It then boots the image, exercises every Kickgate path, and saves the recorded policy:

- the culprit scan and demotion;
- a crash restart, service and group restarts, and a stop-kicking decision;
- a killed and restarted watchdog driver;
- every kgwebd endpoint.

Run the script again after changing what a component does. `secpolused.custom` (in `image/snippets/`) declares the priorities that must exist above the `-P 30` cap.

## Kickgate on the secure image (QEMU)

What we checked is Kickgate's own behaviour on this image: every Kickgate component starts and the station works; a CPU hog is named and demoted with nothing restarted; a killed watchdog driver is restarted by slm and adopts the running timer; a crashed service is restarted. Campaign 3 (`scenarios/campaign3/`) measures Kickgate on this image against pre-registered rules. The earlier campaigns ran without the policy.

## What else the policy grants

The policy was recorded from use while the test harness also ran, so it also holds grants that serve the harness
rather than Kickgate: for example, root's shell may send the signals the harness injects (9, 11, 16, 17, 25), and the
stand-in workloads have their own rules. A deployment would regenerate the policy without the harness. The process-query
grant for kickgated lists the uids seen during generation; a deployment should widen it to every uid it supervises.
