Disclosures:

- Pilot runs before the campaign (not counted): they found that the security-policy image denied the test
  harness's serial-console writes (the policy was then regenerated with the harness running). A second round
  of pilots, named pilot3/pilot4, started their observer at priority 30, which the policy does not grant to the
  harness's shell, so their scenarios never started; campaign runs use priority 29 as pre-registered. While
  diagnosing this, the runner gained a check that the scenario's first line appears, with up to three
  relaunches recorded in each run's harness.txt.
  Kickgate's code and the thresholds were not changed after the pilots.
- Arm S is Kickgate's behaviour on an image that enforces the security policy; it is not a measurement of
  the policy mechanism.
