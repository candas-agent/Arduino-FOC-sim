# [#604](https://github.com/simplefoc/Arduino-FOC/pull/604) LowsideCurrentSense: wait for the first ADC conversion before calibrating the offsets

By Candas1. Commit `ddd124ac1c`, tested on 2026-12-28.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/README.md) | 878 | 0 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/targeted.md) | 675 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/low_side.md) | 773 | 2 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

2 of the 2 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| low-side | [tune (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/step_tune.md) | 2 | `phased/gimbal_light-magnetic_pwm-3pwm_cs-foc_current-cascade-sine-sense_errors-none` | p1 P1 iq 0 iq overshoot_pct 40.03 (dev 19.3) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_hall.md) | 1 | `angle_hall/gimbal_load/half@dead_time` | failed on dev |

## Files changed

- `src/current_sense/LowsideCurrentSense.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 604 --phased`
