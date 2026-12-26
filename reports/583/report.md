# [#583](https://github.com/simplefoc/Arduino-FOC/pull/583) fix(foc utils): restore the FLT_MIN guard in _atan2()

By stijncarelsbergh. Commit `f43a780db1`, tested on 2026-12-26.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/README.md) | 877 | 0 | 8 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/targeted.md) | 673 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/low_side.md) | 773 | 0 | 0 |

838 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [mxlemming_hub](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/mxlemming_hub.md) | 8 | `mxlemming_hub/velocity` | failed on dev |
| targeted | [Extreme values and accuracy](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_extremes.md) | 1 | `extremes/angles` | a part of it: _atan2 [0] |

## Files changed

- `src/common/foc_utils.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 583 --phased`
