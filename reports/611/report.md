# [#611](https://github.com/simplefoc/Arduino-FOC/pull/611) Limit combined d/q voltage vector magnitude in loopFOC

By KY-google. Commit `3320b43cd8`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/README.md) | 878 | 1 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/targeted.md) | 862 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/phased.md) | 1837 | 49 | 10 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/low_side.md) | 773 | 2 | 0 |

763 of the 847 simulations of the examples compared give the same numbers as dev.

2 of the 2 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [edge_hub_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/edge_hub_hall.md) | 1 | `edge_hub_hall/limits` | p2 M20 speed ripple_pp 0.1337 (dev 0.0735) +2 more |
| end-to-end | [angle (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_angle.md) | 28 | `phased/nema17-encoder-4pwm_cs-foc_current-nocascade-sine-slow_mcu-none` | p11 P4 move -3 angle settling_time 0.1042 (dev 0.09119) |
| end-to-end | [angle (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_angle.md) | 21 | `phased/nema17_load-magnetic-2pwm-estimated_current-cascade-sine-perfect-none` | p8 P4 move 3 angle settling_time 0.18 (dev 0.08899) +1 more |
| low-side | [start-up, zero (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_sensor.md) | 1 | `phased/gimbal_load-encoder-3pwm_cs-voltage-nocascade-sine-cogging-none` | align setup zero zero_error 0.05892 (dev 0.005774) |
| low-side | [velocity (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_velocity.md) | 1 | `phased/gimbal_load-openloop-3pwm_cs_ac-foc_current-cascade-svpwm-bemf_harmonics-none` | 3 velocity mean speed 2 0.0509 (limit 0.05) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/sensor_encoder.md) | 10 | `phased/drone-encoder-3pwm-estimated_current-nocascade-svpwm-cogging-none` | failed on dev |

## Files changed

- `src/common/base_classes/FOCMotor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 611 --phased`
