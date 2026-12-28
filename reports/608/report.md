# [#608](https://github.com/simplefoc/Arduino-FOC/pull/608) Start LowPassFilter from the first sample instead of from zero

By eps82-pitt. Commit `6d3342ae4f`, tested on 2026-12-28.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/README.md) | 878 | 0 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/targeted.md) | 675 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/low_side.md) | 773 | 0 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_hall.md) | 1 | `angle_hall/gimbal_load/half@dead_time` | failed on dev |
| targeted | [Calculations](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/targeted_math.md) | 1 | `math/filter` | a new low-pass filter starts from 0 instead of its first input (simplefoc/Arduino-FOC#433, fixed by simplefoc/Arduino-FOC PR 608). Hidden in a running motor: with a measured sampling time, a filter not called for 0.3 s starts again from its input, and the start of the motor takes longer; not with a fixed sampling time |

## Files changed

- `src/common/lowpass_filter.cpp`
- `src/common/lowpass_filter.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 608 --phased`
