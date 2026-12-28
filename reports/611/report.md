# [#611](https://github.com/simplefoc/Arduino-FOC/pull/611) Limit combined d/q voltage vector magnitude in loopFOC

By KY-google. Commit `3320b43cd8`, tested on 2026-12-28.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/README.md) | 878 | 1 | 2 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/targeted.md) | 675 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/phased.md) | 1837 | 47 | 9 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/low_side.md) | 773 | 1 | 0 |

816 of the 847 simulations of the examples compared give the same numbers as dev.

1 of the 1 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [edge_hub_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/edge_hub_hall.md) | 1 | `edge_hub_hall/limits` | p2 M20 speed ripple_pp 0.1337 (dev 0.0735) +2 more |
| end-to-end | [angle (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/step_angle.md) | 28 | `phased/nema17-encoder-4pwm_cs-foc_current-nocascade-sine-slow_mcu-none` | p11 P4 move -3 angle settling_time 0.1042 (dev 0.09119) |
| end-to-end | [angle (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/step_angle.md) | 19 | `phased/nema17_load-magnetic-2pwm-estimated_current-cascade-sine-perfect-none` | p8 P4 move 3 angle settling_time 0.18 (dev 0.08899) +1 more |
| low-side | [velocity (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/step_velocity.md) | 1 | `phased/gimbal_load-openloop-3pwm_cs_ac-foc_current-cascade-svpwm-bemf_harmonics-none` | 3 velocity mean speed 2 0.0509 (limit 0.05) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_hall.md) | 1 | `angle_hall/gimbal_load/half@dead_time` | failed on dev |
| examples | [fuzz](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/fuzz.md) | 1 | `fuzz/edge_hub_hall/29` | failed on dev |
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/sensor_encoder.md) | 9 | `phased/nema17-encoder-4pwm_cs-estimated_current-cascade_ff-sine-perfect-none` | failed on dev |

## Files changed

- `src/common/base_classes/FOCMotor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 611 --phased`
