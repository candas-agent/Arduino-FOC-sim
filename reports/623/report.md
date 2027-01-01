# [#623](https://github.com/simplefoc/Arduino-FOC/pull/623) More accurate _sqrtApprox, add _invSqrtApprox

By candas-agent, draft. Commit `61ce8a17bb`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 1 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 102 | 6 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/low_side.md) | 773 | 15 | 4 |

53 of the 3488 tests were not played: their program is the same as with dev, byte for byte, so their result is too.

842 of the 847 simulations of the examples compared give the same numbers as dev.

14 of the 15 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [fuzz](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/fuzz.md) | 1 | `fuzz/edge_hub_hall/36` | overcurrent (peak 8.49292) |
| end-to-end | [torque (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 56 | `phased/nema17-magnetic-4pwm_cs-dc_current-cascade-sine-perfect-none` | p2 P2 dc_current 0.3 iq overshoot_pct 1.26 (dev 0) |
| end-to-end | [torque (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 44 | `phased/hub-encoder-3pwm_cs-dc_current-cascade_ff-svpwm-sense_errors-none` | p2 P2 dc_current 1 iq abs_mean_error 0.03303 (dev 0.01087) +1 more |
| end-to-end | [angle (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 1 | `phased/gimbal_light-hall_smooth-3pwm_cs_ac-dc_current-cascade_ff-sine-perfect-none` | p11 P4 move -6.2832 angle: never settled within 0.238 of -5.102 |
| end-to-end | [torque (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 1 | `phased/nema17_load-magnetic_pwm-4pwm_cs-dc_current-nocascade-sine-motor_values-none` | p2 P2 dc_current 0.3 iq overshoot_pct 2.151 (dev 0) +1 more |
| low-side | [angle (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 7 | `phased/gimbal-hall_smooth-3pwm_cs-dc_current-cascade-sine-perfect-none` | p10 P4 move 6.2832 angle ripple_pp 0.01221 (dev 0) |
| low-side | [velocity (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_velocity.md) | 3 | `phased/hub-encoder-3pwm_cs-dc_current-cascade-svpwm-perfect-none` | p5 P3 v 3 speed settling_time 0.2404 (dev 0.2164) |
| low-side | [ff (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_ff.md) | 2 | `phased/gimbal_light-magnetic-3pwm_cs-dc_current-cascade_ff-sine-perfect-none` | p12 P5 before angle ripple_pp 0.01332 (dev 0) |
| low-side | [angle (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 1 | `phased/gimbal_load-hall-3pwm_cs-dc_current-cascade-svpwm-cogging-none` | p11 P4 move -6.2832 angle ripple_pp 0.05185 (dev 0.01593) +1 more |
| low-side | [torque (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 1 | `phased/hub-encoder-3pwm_cs-dc_current-cascade_ff-svpwm-sense_errors-none` | p2 P2 dc_current 1 iq abs_mean_error 0.03477 (dev 0.01266) +1 more |
| low-side | [velocity (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_velocity.md) | 1 | `phased/gimbal-magnetic-3pwm_cs-dc_current-cascade_ff-svpwm-motor_values-none` | p7 P3 v 2 speed settling_time 0.188 (dev 0.08299) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_encoder.md) | 4 | `phased/nema17-encoder-hybrid_cs_bc-dc_current-cascade-sine-perfect-none` | failed on dev |
| end-to-end | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_hall_smooth.md) | 2 | `phased/drone-hall_smooth-3pwm_cs-dc_current-cascade_ff-svpwm-hall_errors-none` | failed on dev |
| low-side | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_hall_smooth.md) | 3 | `phased/gimbal_light-hall_smooth-3pwm_cs-dc_current-cascade-sine-perfect-none` | failed on dev |
| low-side | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_hall.md) | 1 | `phased/gimbal-hall-3pwm_cs-dc_current-cascade_ff-sine-sense_errors-none` | failed on dev |

## Files changed

- `src/common/foc_utils.cpp`
- `src/common/foc_utils.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 623 --phased`
