# 1.0.0-beta.1: host validation evidence

Date: 2026-11-28 (US Pacific). This is a host-validated beta candidate, not a stable or hardware-certified release.

## Results

The original archive was kept local. The host test bundle was built by GitHub Actions, downloaded and executed locally against a user-supplied Peggle v1.1 IPG. No original asset or executable was committed or uploaded to CI.

| Gate | Result |
|---|---|
| ZIP integrity | 174 entries; no CRC errors |
| Level parser | 55/55, 5,893 object definitions and 848 movers |
| Level setup/backgrounds | 55/55 |
| Original-data physics audit | 660 shots, 0 failures |
| Engine tests with original IPG | Pass (including ten power fixtures, original challenge parsing, audio and texture decoding) |
| Original-asset Adventure game-loop smoke | Pass; 53 frames in simulated event timeline |
| Synthetic menu/game-loop smoke | All four modes, settings, and Adventure recovery pass |
| Host performance benchmark | All 55 original boards |
| Legal-shot Adventure completion | 55/55; 65,362 candidate shots across initial runs/retries |
| Legal-shot Challenge completion | 75/75; 362,703 candidate shots across initial runs/retries and duel rechecks |
| Native MIPS build | Pass |
| Physical Q2 | Pending |

The initial two-attempt runs completed 50 Adventure boards and 56 challenges. Retrying the inconclusive cases up to 20 attempts completed all five remaining Adventure boards and 18 more challenges. Challenge #38 (ID 16) was the final inconclusive case. The revised validator used a denser legal angle grid and release phases for the final few pegs and completed #38 on attempt 3 (score 434,950). The runtime engine was not modified to obtain these results. Both the 15 single-board and five three-board duels passed the revised validator with the runtime's random-opponent mapping. No invalid engine states were reported by these searches.

## Reproduce

Use the user-owned original IPG locally. Build or download the host-validation artifact from these CI runs:

- [Initial validator (beaec1c)](https://github.com/lampsonlnguyen/q2-pego/actions/runs/46212267658).
- [Refined validator (332e413)](https://github.com/lampsonlnguyen/q2-pego/actions/runs/46212562553).

```sh
make check IPG="/path/to/Peggle (v1.1).ipg"
make audit IPG="/path/to/Peggle (v1.1).ipg"
make host-validation
make bench IPG="/path/to/Peggle (v1.1).ipg"
IPG="/path/to/Peggle (v1.1).ipg"
build/validate-test "$IPG" adventure 2
build/validate-test "$IPG" challenge 2
# Repeat inconclusive indices individually with a wider search:
build/validate-test "$IPG" challenge 20 38 38
build/validate-test "$IPG" challenge 20 41 55
build/validate-test "$IPG" challenge 20 61 65
```

A nonzero exit with INCONCLUSIVE is a bounded-search failure, not a proof of impossibility; ERROR is a load or invariant failure. PASS denotes at least one successful legal-input run, not exhaustive testing of every random seed, master selection, or shot. The validation runs exercise shared engine/rule code; they are not 130 separate full UI playthroughs on the physical device.

## Stable release gate

Test the actual MIPS build on Q2 with user-owned IPG and optional prepared music. Check launch/exit, touch and clickwheel, all four modes, sound mixing, Fever and power animations, recovery after shutdown, and game performance on dense/moving boards. Inspect pego.log for profile timings and report firmware version. Verify battery drain, process RSS and audio behavior on hardware. Original timing and some rules remain reconstructed approximations. No stable release is claimed.
