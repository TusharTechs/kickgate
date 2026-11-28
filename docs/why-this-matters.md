# Why this matters

Two public cases show the two gaps Kickgate closes. They are cited for the *class* of failure only. Kickgate was not built for these systems or tested on them, and we do not claim it would have prevented either.

## 1. A watchdog that is kicked by something that is still alive

Reporting on the 2013 Bookout v. Toyota trial described how the engine controller's watchdog was serviced. In that account, based on the analysis of the plaintiffs' expert Michael Barr, "the watchdog was satisfied by nothing more than a timer-tick interrupt service routine". So in most scenarios where a task failed, the interrupt kept running and the watchdog never reset the controller.
Source: M. Dunn, *Toyota's killer firmware: Bad design and its consequences*, EDN, 28 October 2013 (secondary reporting, not the trial record).

**What Kickgate does instead.** The hardware watchdog is kicked only while every critical service proves *progress*. Each service reports, from its own work loop, a work counter that must advance; a timer or a heartbeat thread does not produce that report. In campaign 1, with a livelocked or wedged service, a conventional kicker kept kicking and the station was not working at the end of any of 10/10 runs. Kickgate had it working again in 10/10 (`docs/results-campaign1.md`).

## 2. A reset that hides why it happened

In 1997, Mars Pathfinder's flight computer kept resetting itself. A watchdog noticed that the high-priority bus management task had not run for too long, and it reset the whole system. The cause was priority inversion. A low-priority task held a mutex the bus task needed, and a medium-priority task kept the low-priority one from running. Engineers found it only by reproducing the resets on a replica on the ground with full tracing turned on.
Source: M. Jones, *What really happened on Mars Rover Pathfinder*, 7 December 1997, an account of D. Wilner's talk at the IEEE Real-Time Systems Symposium (reproduced at cs.cornell.edu/courses/cs614/1999sp/papers/pathfinder.html).

**What Kickgate does instead.** When several services stop working at once, kickgated measures which thread is taking the CPU above them. It names that thread and lowers its priority before it considers a restart or a reset. If a reset still happens, the reason is written durably first and reported by the next boot, so the operator gets it from `kgctl why` without a trace session. Campaign 2 (`docs/results-campaign2.md`) measures this against a conventional kicker at the same priority and against Kickgate with the scan turned off.

Kickgate handles CPU starvation, which is what the Pathfinder bus task suffered. It does not detect or fix priority inversion on a mutex as such. That remains the job of priority inheritance, which QNX mutexes provide.
