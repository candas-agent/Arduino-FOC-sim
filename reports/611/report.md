# [#611](https://github.com/simplefoc/Arduino-FOC/pull/611) Limit combined d/q voltage vector magnitude in loopFOC

By KY-google. Commit `3320b43cd8`, tested on 2026-12-27.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/tests/README.md) | 877 | 1 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/targeted.md) | 673 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/phased.md) | 1837 | 56 | 15 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/tests/low_side.md) | 773 | 1 | 2 |

821 of the 846 simulations of the examples compared give the same numbers as dev.

1 of the 1 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [edge_hub_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/tests/edge_hub_hall.md) | 1 | `edge_hub_hall/limits` | p2 M20 speed ripple_pp 0.1082 (dev 0.0503) +1 more |
| end-to-end | [angle (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/tests/step_angle.md) | 28 | `phased/nema17_load-encoder-2pwm-estimated_current-cascade-sine-perfect-none` | p8 P4 move 3 angle settling_time 0.1522 (dev 0.08217) +1 more |
| end-to-end | [angle (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/tests/step_angle.md) | 28 | `phased/nema17_load-magnetic-2pwm-estimated_current-cascade-sine-perfect-none` | p8 P4 move 3 angle settling_time 0.174 (dev 0.08499) +1 more |
| low-side | [velocity (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/tests/step_velocity.md) | 1 | `phased/gimbal_load-openloop-3pwm_cs_ac-foc_current-cascade-svpwm-bemf_harmonics-none` | 3 velocity mean speed 2 0.05088 (limit 0.05) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/tests/sensor_encoder.md) | 15 | `phased/nema17-encoder-4pwm_cs-dc_current-cascade-sine-perfect-none` | a part of it: angle |
| low-side | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/tests/sensor_encoder.md) | 1 | `phased/gimbal-encoder-3pwm_cs-foc_current-nocascade-sine-sense_errors-none` | failed on dev |
| low-side | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/tests/sensor_hall.md) | 1 | `phased/drone-hall-3pwm_cs-dc_current-cascade-sine-motor_values-none` | a part of it: limits |

## Files changed

- `src/common/base_classes/FOCMotor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 611 --phased`
