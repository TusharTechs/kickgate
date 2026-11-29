Disclosures:

- Pilot runs before the campaign (not counted): they found that our security policy omitted a grant the test
  harness needs (writes to the serial console) (the policy was then regenerated with the harness running). A second round
  of pilots, named pilot3/pilot4, started their observer at priority 30, which the policy does not grant to the
  harness's shell, so their scenarios never started; campaign runs use priority 29 as pre-registered. While
  diagnosing this, the runner gained a check that the scenario's first line appears, with up to three
  relaunches recorded in each run's harness.txt.
  Kickgate's code and the thresholds were not changed after the pilots.
- Arm S is Kickgate's behaviour on an image that enforces the security policy; it is not a measurement of
  the policy mechanism.
- **Arm S, fault F6 was not tested.** Its fault is sent as SIGUSR2 from the harness's shell, and our security policy
  (recorded while the harness never sent SIGUSR2) omitted that signal, so the services were never wedged:
  no run shows any reaction from kickgated. The five runs meet the rule vacuously and are reported as NOT TESTED.
  Found after the campaign; a validity column ("fault drew a reaction", added 2026-11-29, changing no pass rule)
  now marks such cells in every version-2 report.
