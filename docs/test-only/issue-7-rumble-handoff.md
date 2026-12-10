# TEST ONLY — Elite Force X issue #7 handoff rehearsal

**Do not merge.** This draft contains documentation only. No fix or Xbox hardware result is claimed, and the original issue should not be edited or closed.

## Scope and pins

- [Issue #7](https://github.com/GTTeancum/Star-Trek-Elite-Force-X/issues/7): force feedback starts, for example after taking a hit, and continues indefinitely. This is the entire report; affected build, mode, and controller are unspecified.
- Baseline for comparison: public v0.9.4, unless the reporter identifies another affected version. A failure to reproduce on v0.9.4 is not closure.
- Candidate to build: `60668d1d990bb0d48ebd1f2789bf14e0612d4811` (actual source revision, not this docs-only PR head). Includes the existing #6 campaign rumble change `1fc7ce1ce8b03b5f8b9f4850530a3e5cdb7f13b7`. This is a hypothesis for #7, not a new patch. The #6 single-shot case is a control, not a second #7 requirement.
- `python3 scripts/tests/verify_issue6_rumble.py` runs simulated feedback and firing/dispatch checks when Python and a C++ compiler are available. It cannot certify a damage event or physical controller.

## Paste into local Codex

Read this handoff and the draft PR. In a disposable worktree, use the existing Xbox build procedure for the pinned candidate source, recording both the source SHA and SHA-256 of the resulting campaign `default.xbe`. Do not install new SDKs or use a different checkout silently. For original Xbox testing, use separate test installs/saves. Record Xbox setup, controller/adapter, build, mode and test location.

1. On the affected setup, launch with vibration on. Take one hit in a repeatable situation and then stay out of further damage without firing, pausing or unplugging the controller. Record if feedback starts and if it stops without another input. Repeat three times on baseline and candidate using the same controller and save.
2. As a separate campaign control, fire one shot and release; verify the expected short feedback still occurs and then stops. If available, repeat with an original controller as a control, not a substitute for the reported device.
3. If #7 happened in Holomatch, report that separately. Do not use a campaign-only result to sign off on Holomatch.

Post **one new top-level comment on this rehearsal PR only**, with `PASS`, `FAIL`, or `BLOCKED`, the tested source SHA, observed durations, setup and only relevant evidence. PASS requires a reproduced baseline and a candidate that delivers ordinary feedback then stops by itself on the matched setup. Persistent rumble or missing normal feedback on the candidate is FAIL. Missing hardware, failure to reproduce baseline, or missing build inputs is BLOCKED or inconclusive, not PASS. No source changes, issue comment, merge, or release.

For the cloud-only transport rehearsal, report **BLOCKED — hardware not run** and clearly label it as a transport check. Do not imply local Codex or original Xbox actually ran.
