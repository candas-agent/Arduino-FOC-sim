# [#583](https://github.com/simplefoc/Arduino-FOC/pull/583) fix(foc utils): restore the FLT_MIN guard in _atan2()

By stijncarelsbergh. Commit `f43a780db1`, tested on 2026-12-29.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/targeted.md) | 675 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/low_side.md) | 773 | 0 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Extreme values and accuracy](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/targeted_extremes.md) | 1 | `extremes/angles` | a part of it: _atan2 [0] |

## Files changed

- `src/common/foc_utils.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 583 --phased`
