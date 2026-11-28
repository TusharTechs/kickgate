Disclosures:

- Pilot runs before the campaign (not counted): they found that the security-policy image denied the test
  harness's serial-console writes (the policy was then regenerated with the harness running) and that a
  scenario launched right after boot on that image could be lost (the runner now checks for the scenario's
  first line and relaunches it, at most three times, recording each retry in the run's harness.txt).
  Kickgate's code and the thresholds were not changed after the pilots.
- Arm S is Kickgate's behaviour on an image that enforces the security policy; it is not a measurement of
  the policy mechanism.
