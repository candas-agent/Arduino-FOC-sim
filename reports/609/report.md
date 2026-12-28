# [#609](https://github.com/simplefoc/Arduino-FOC/pull/609) Align Trapezoid_150 with the other modulation modes

By eps82-pitt. Commit `84502170b7`, tested on 2026-12-28.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/README.md) | 878 | 1 | 3 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/targeted.md) | 675 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/low_side.md) | 773 | 0 | 0 |

828 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [trapezoid_150](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/trapezoid_150.md) | 1 | `trapezoid_150/gimbal_load/step@dead_time` | p3 T0 speed overshoot_pct 15.54 (dev 10.82) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [trapezoid_150](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/trapezoid_150.md) | 2 | `trapezoid_150/gimbal_load/slow@bemf_harmonics` | failed on dev |
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_hall.md) | 1 | `angle_hall/gimbal_load/half@dead_time` | failed on dev |
| targeted | [Sensor alignment, trapezoidal modulation](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/targeted_trapezoidal_alignment.md) | 1 | `trapezoidal_alignment/gimbal/Trapezoid_150` | sensor alignment with a trapezoidal modulation: the alignment angle (3/2 pi) is on the limit of two sectors, the field is about 30 electrical degrees away from it and the zero angle is wrong by as much |

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [Sensor alignment, trapezoidal modulation](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/targeted_trapezoidal_alignment.md) | 1 | `trapezoidal_alignment/hub/Trapezoid_150` | speed forward: true mean 0.00 rad/s, target 4.00 (dev: electrical angle at rest) |

## Files changed

- `src/BLDCMotor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 609 --phased`
