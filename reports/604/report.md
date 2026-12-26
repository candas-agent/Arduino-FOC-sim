# [#604](https://github.com/simplefoc/Arduino-FOC/pull/604) LowsideCurrentSense: wait for the first ADC conversion before calibrating the offsets

By Candas1. Commit `ddd124ac1c`, tested on 2026-12-26.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/targeted.md) | 673 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/low_side.md) | 773 | 2 | 2 |

846 of the 846 simulations of the examples compared give the same numbers as dev.

2 of the 2 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| low-side | [tune (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_tune.md) | 2 | `phased/gimbal_light-magnetic_pwm-3pwm_cs-foc_current-cascade-sine-sense_errors-none` | p1 P1 iq 0 iq ripple_pp 0.08942 (dev 0.04997) +1 more |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| low-side | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_hall.md) | 1 | `phased/gimbal-hall-3pwm_cs-foc_current-cascade_ff-svpwm-hall_errors-none` | failed on dev |
| low-side | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_hall_smooth.md) | 1 | `phased/gimbal-hall_smooth-3pwm_cs-estimated_current-nocascade-svpwm-hall_errors-none` | failed on dev |

## Files changed

- `src/current_sense/LowsideCurrentSense.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 604 --phased`
