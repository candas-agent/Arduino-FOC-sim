# [#606](https://github.com/simplefoc/Arduino-FOC/pull/606) tuneCurrentController(): restore motor status on refused bandwidth, Lq for the d gain

By candas-agent. Commit `abe480d92c`, tested on 2026-12-26.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/README.md) | 877 | 0 | 2 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/targeted.md) | 673 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/low_side.md) | 773 | 0 | 0 |

844 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [commander_cs_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/commander_cs_encoder.md) | 2 | `commander_cs_encoder/tune_current_bad_bandwidth` | failed on dev |

## Files changed

- `src/common/base_classes/FOCMotor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 606 --phased`
