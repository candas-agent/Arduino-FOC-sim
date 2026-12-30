# [#583](https://github.com/simplefoc/Arduino-FOC/pull/583) fix(foc utils): restore the FLT_MIN guard in _atan2()

By stijncarelsbergh. Commit `f43a780db1`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/targeted.md) | 862 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/phased.md) | 1837 | 0 | 1 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/low_side.md) | 773 | 1 | 0 |

789 of the 847 simulations of the examples compared give the same numbers as dev.

1 of the 1 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| low-side | [start-up, zero (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_sensor.md) | 1 | `phased/gimbal_load-encoder-3pwm_cs-voltage-nocascade-sine-cogging-none` | align setup zero zero_error 0.05892 (dev 0.005774) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Extreme values and accuracy](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_extremes.md) | 1 | `extremes/angles` | a part of it: _atan2 [0] |
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/sensor_encoder.md) | 1 | `phased/drone-encoder-3pwm-estimated_current-nocascade-svpwm-cogging-none` | failed on dev |

## Files changed

- `src/common/foc_utils.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 583 --phased`
