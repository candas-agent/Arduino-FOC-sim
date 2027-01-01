# [#617](https://github.com/simplefoc/Arduino-FOC/pull/617) Enforce FOCMotorStatus safety gates, PWM neutralization on denied transitions, and state resets

By AdoHaha, draft. Commit `1e767f800a`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 1 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 105 | 20 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/low_side.md) | 773 | 103 | 11 |

801 of the 847 simulations of the examples compared give the same numbers as dev.

36 of the 103 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [full_control_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/full_control_encoder.md) | 1 | `full_control_magnetic/modes` | p4 A5 speed settling_time 0.144 (dev 0.124) |
| end-to-end | [limits (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_limits.md) | 26 | `phased/gimbal-magnetic-3pwm-voltage-cascade-sine-perfect-none` | p11 P6 velocity limit speed settling_time 0.143 (dev 0.07399) |
| end-to-end | [limits (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_limits.md) | 21 | `phased/gimbal-encoder-3pwm-voltage-cascade-sine-perfect-none` | p11 P6 velocity limit speed settling_time 0.1425 (dev 0.07446) |
| end-to-end | [angle (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 13 | `phased/gimbal_light-hall_smooth-3pwm-estimated_current-cascade-sine-perfect-none` | p8 P4 move 6.2832 angle ripple_pp 0.1567 (dev 0) +2 more |
| end-to-end | [angle (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 12 | `phased/gimbal-hall-3pwm-voltage-cascade_ff-svpwm-dead_time-none` | p8 P4 move 6.2832 angle settling_time 1.051 (dev 0.474) |
| end-to-end | [angle (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 6 | `phased/hub-encoder-3pwm_cs-foc_current-cascade-sine-perfect-none` | p10 P4 move 3 angle settling_time 0.3955 (dev 0.3375) |
| end-to-end | [angle (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 4 | `phased/hub-magnetic-3pwm_cs-foc_current-cascade-sine-perfect-none` | p10 P4 move 3 angle settling_time 0.395 (dev 0.335) |
| end-to-end | [limits (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_limits.md) | 3 | `phased/gimbal_light-magnetic_i2c-3pwm_cs-foc_current-cascade_ff-sine-cogging-none` | p16 P6 velocity limit speed settling_time 0.3882 (dev 0.3282) |
| end-to-end | [torque (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 3 | `phased/drone-magnetic-3pwm_cs-dc_current-cascade_ff-sine-dead_time-none` | p2 P2 dc_current 1 iq settling_time 0.001965 (dev 0.0012) |
| end-to-end | [tune (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 3 | `phased/hub-encoder-3pwm_cs-dc_current-cascade_ff-svpwm-sense_errors-none` | p1 P1 iq 0 iq ripple_pp 0.3191 (dev 0.1176) +1 more |
| end-to-end | [tune (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 3 | `phased/hub-magnetic-3pwm_cs-dc_current-cascade-sine-slow_mcu-none` | p1 P1 iq 0 iq abs_mean_error 0.001652 (dev 0.0003809) |
| end-to-end | [torque (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 2 | `phased/drone-encoder-3pwm_cs-dc_current-nocascade-svpwm-dead_time-none` | p2 P2 dc_current 1 iq settling_time 0.001963 (dev 0.0012) |
| end-to-end | [torque (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 2 | `phased/drone-hall-3pwm_cs-dc_current-cascade_ff-sine-dead_time-none` | p2 P2 dc_current 1 iq settling_time 0.003 (dev 0.001) |
| end-to-end | [torque (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 2 | `phased/drone-hall_smooth-3pwm_cs-dc_current-cascade-svpwm-dead_time-none` | p2 P2 dc_current 1 iq settling_time 0.002996 (dev 0.000996) |
| end-to-end | [angle (magnetic_analog)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 1 | `phased/nema17-magnetic_analog-4pwm_cs-estimated_current-cascade-sine-adc_10bit-none` | p11 P4 move -3 angle ripple_pp 0.012 (dev 0) |
| end-to-end | [ff (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_ff.md) | 1 | `phased/drone-magnetic-3pwm_cs-dc_current-cascade_ff-svpwm-cogging-none` | p14 P5 ff end angle ripple_pp 0.00883 (dev 0) |
| end-to-end | [torque (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 1 | `phased/hub-magnetic_i2c-3pwm_cs-dc_current-cascade_ff-sine-dead_time-none` | p2 P2 dc_current 1 iq settling_time 0.01183 (dev 0.004031) +1 more |
| end-to-end | [tune (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 1 | `phased/nema17_load-magnetic_pwm-4pwm_cs-dc_current-nocascade-sine-motor_values-none` | p1 P1 iq 0 iq overshoot_pct 7.747 (dev 0.7831) |
| end-to-end | [velocity (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_velocity.md) | 1 | `phased/gimbal_light-hall_smooth-3pwm_cs-estimated_current-cascade-sine-hall_errors-none` | 3 velocity mean speed -10 0.2152 (limit 0.2) |
| low-side | [limits (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_limits.md) | 22 | `phased/gimbal-magnetic-3pwm_cs-voltage-cascade-sine-perfect-none` | p13 P6 velocity limit speed settling_time 0.143 (dev 0.07399) |
| low-side | [limits (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_limits.md) | 21 | `phased/gimbal-encoder-3pwm_cs-voltage-cascade-sine-perfect-none` | p13 P6 velocity limit speed settling_time 0.1425 (dev 0.07446) |
| low-side | [angle (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 13 | `phased/gimbal_light-hall-3pwm_cs-estimated_current-cascade-sine-perfect-none` | p10 P4 move 6.2832 angle settling_time 0.472 (dev 0.382) +2 more |
| low-side | [angle (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 11 | `phased/hub-encoder-3pwm_cs-dc_current-cascade-sine-perfect-none` | p10 P4 move 3 angle settling_time 0.4034 (dev 0.3634) +1 more |
| low-side | [angle (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 10 | `phased/gimbal_light-hall_smooth-3pwm_cs-estimated_current-cascade-sine-hall_errors-none` | p10 P4 move 6.2832 angle ripple_pp 0.1299 (dev 0) +1 more |
| low-side | [angle (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 9 | `phased/hub-magnetic-3pwm_cs-dc_current-cascade-sine-perfect-none` | p11 P4 move -3 angle settling_time 0.432 (dev 0.324) |
| low-side | [torque (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 3 | `phased/drone-magnetic-3pwm_cs-dc_current-cascade_ff-sine-dead_time-none` | p2 P2 dc_current 1 iq settling_time 0.002065 (dev 0.000845) |
| low-side | [limits (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_limits.md) | 2 | `phased/gimbal_light-magnetic_i2c-3pwm_cs-foc_current-cascade_ff-sine-cogging-none` | p16 P6 velocity limit speed settling_time 0.4102 (dev 0.3152) |
| low-side | [torque (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 2 | `phased/drone-encoder-3pwm_cs-dc_current-nocascade-svpwm-dead_time-none` | p2 P2 dc_current 1 iq settling_time 0.002 (dev 0.0008) |
| low-side | [torque (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 2 | `phased/drone-hall-3pwm_cs-dc_current-cascade_ff-sine-dead_time-none` | p2 P2 dc_current 1 iq settling_time 0.003 (dev 0.001) |
| low-side | [torque (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 2 | `phased/drone-hall_smooth-3pwm_cs-dc_current-cascade-svpwm-dead_time-none` | p2 P2 dc_current 1 iq settling_time 0.002996 (dev 0.000996) |
| low-side | [tune (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 2 | `phased/drone-magnetic-3pwm_cs-foc_current-cascade_ff-sine-sense_errors-none` | p1 P1 iq 0 iq overshoot_pct 51.05 (dev 8.522) |
| low-side | [tune (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 2 | `phased/gimbal_light-magnetic_pwm-3pwm_cs-foc_current-cascade-sine-sense_errors-none` | p1 P1 iq 0 iq overshoot_pct 151.5 (limit 150) +3 more |
| low-side | [limits (magnetic_analog)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_limits.md) | 1 | `phased/gimbal_light-magnetic_analog-3pwm_cs-foc_current-cascade_ff-svpwm-slow_mcu-none` | p16 P6 velocity limit speed settling_time 0.4538 (dev 0.3828) |
| low-side | [torque (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 1 | `phased/hub-magnetic_i2c-3pwm_cs-dc_current-cascade_ff-sine-dead_time-none` | p2 P2 dc_current 1 iq settling_time 0.01166 (dev 0.004071) +1 more |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_encoder.md) | 17 | `phased/nema17-encoder-4pwm_cs-estimated_current-cascade_ff-sine-perfect-none` | failed on dev |
| end-to-end | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_hall.md) | 2 | `phased/drone-hall-3pwm_cs-dc_current-cascade-sine-motor_values-none` | a part of it: angle |
| end-to-end | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_hall_smooth.md) | 1 | `phased/gimbal_light-hall_smooth-3pwm_cs_ac-dc_current-cascade_ff-sine-perfect-none` | failed on dev |
| low-side | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_hall.md) | 8 | `phased/drone-hall-3pwm_cs-dc_current-cascade-sine-motor_values-none` | a part of it: angle |
| low-side | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_hall_smooth.md) | 3 | `phased/gimbal_light-hall_smooth-3pwm_cs-dc_current-cascade-sine-perfect-none` | failed on dev |

## Files changed

- `src/BLDCMotor.cpp`
- `src/BLDCMotor.h`
- `src/HybridStepperMotor.cpp`
- `src/HybridStepperMotor.h`
- `src/StepperMotor.cpp`
- `src/StepperMotor.h`
- `src/common/base_classes/FOCMotor.cpp`
- `src/common/base_classes/FOCMotor.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 617 --phased`
