# [#597](https://github.com/simplefoc/Arduino-FOC/pull/597) Share timestep value for all of move() and loopFOC()

By Moddingear. Commit `188fe0ab7a`, tested on 2026-12-26.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/README.md) | 877 | 113 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/targeted.md) | 673 | 78 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/phased.md) | 1837 | 455 | 13 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/low_side.md) | 773 | 184 | 6 |

227 of the 846 simulations of the examples compared give the same numbers as dev.

13 of the 184 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [velocity_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/velocity_magnetic.md) | 48 | `velocity_magnetic/gimbal/fast` | p0 start speed settling_time 0.04598 (dev 0.000986) |
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/angle_hall.md) | 28 | `angle_hall/gimbal/half` | p0 start angle settling_time 0.65 (dev 0.023) |
| examples | [angle_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/angle_encoder.md) | 12 | `angle_encoder/gimbal_light/half` | p0 start angle settling_time 0.076 (dev 0) |
| examples | [velocity_i2c](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/velocity_i2c.md) | 4 | `velocity_i2c/gimbal_light/ramp` | p0 start speed settling_time 0.02419 (dev 0.000191) |
| examples | [velocity_pwm](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/velocity_pwm.md) | 4 | `velocity_pwm/gimbal_light/ramp` | p0 start speed settling_time 0.02332 (dev 0.000325) |
| examples | [velocity_analog](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/velocity_analog.md) | 3 | `velocity_analog/gimbal_light/ramp` | p0 start speed settling_time 0.02377 (dev 0.000775) +1 more |
| examples | [angle_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/angle_magnetic.md) | 2 | `angle_magnetic/gimbal_light/small@slow_mcu` | p0 start angle settling_time 0.101 (dev 0.06299) |
| examples | [current_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/current_encoder.md) | 2 | `current_encoder/gimbal_load/small@sense_errors` | p0 start iq settling_time 0.117 (dev 0.005) +1 more |
| examples | [stepper_current_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/stepper_current_encoder.md) | 2 | `stepper_current_encoder/nema17_load/small@sense_errors` | p0 start iq settling_time 0.395 (dev 0.007) +2 more |
| examples | [calibrated_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/calibrated_magnetic.md) | 1 | `calibrated_magnetic/off_centre_magnet` | p0 start speed: never settled within 0.3 of 0 |
| examples | [fuzz](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/fuzz.md) | 1 | `fuzz/edge_hub_hall/29` | overcurrent (peak 21.8075) |
| examples | [hybrid_current_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/hybrid_openloop.md) | 1 | `hybrid_current_encoder/nema17_load/small@sense_errors` | p0 start iq settling_time 0.135 (dev 0) |
| examples | [startup_drone_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/startup_gimbal_encoder.md) | 1 | `startup_drone_encoder/alignment` | p0 start speed iq_rms 0.3161 (dev 0.2292) |
| examples | [startup_drone_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/startup_gimbal_magnetic.md) | 1 | `startup_drone_magnetic/cs_realign_fr` | p0 start speed abs_mean_error 0.02274 (dev 1.378e-06) |
| examples | [startup_gimbal_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/startup_gimbal_magnetic.md) | 1 | `startup_gimbal_magnetic/alignment` | p0 start speed ripple_pp 11.25 (dev 9.441) |
| examples | [startup_hub_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/startup_gimbal_magnetic.md) | 1 | `startup_hub_magnetic/alignment` | p0 start speed ripple_pp 3.883 (dev 3.369) |
| examples | [stepper_full_control_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/stepper_full_control_magnetic.md) | 1 | `stepper_full_control_magnetic/commander_params` | overcurrent (peak 4.63793) |
| targeted | [Rotor angle at power-up](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_start_angle.md) | 24 | `start_angle/drone/magnetic_th00` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.129 s, peak 28.453 |
| targeted | [Hall and motor wires](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_motor_wires_hall.md) | 12 | `motor_wires_hall/drone/ABC_ABC` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.126 s, peak 25.6511 |
| targeted | [Motor wires, magnetic sensor](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_motor_wires_magnetic.md) | 12 | `motor_wires_magnetic/drone/ABC_reversed0` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.129 s, peak 28.453 |
| targeted | [Current sense, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_current_sense_3.md) | 11 | `current_sense_2/gimbal/AB_AC_++` | torque current positive: target 0.300 A, true q 0.266, true d -0.028; read - true: q -0.000, d -0.001 (tolerance 0.033) |
| targeted | [Current sense, low side](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_current_sense_low_side.md) | 8 | `current_sense_low_side/gimbal/ABC_+++` | torque current positive: target 0.300 A, true q 0.296, true d -0.038; read - true: q -0.003, d 0.000 (tolerance 0.033) |
| targeted | [Current sense, noisy readings](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_current_sense_noise.md) | 6 | `current_sense_noise/gimbal/cs_noise0.01_seed1` | torque current positive: target 0.300 A, true q 0.286, true d 0.051; read - true: q -0.001, d -0.001 (tolerance 0.036) |
| targeted | [6PWM driver, motor running](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_six_pwm_motor.md) | 2 | `six_pwm_motor/hub/hardware_Trapezoid_150` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.132 s, peak 20.0557 |
| targeted | [Low-side current sense, top speed](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_low_side_top_speed.md) | 2 | `low_side_top_speed/wheel_top_speed` | highest true current [usual]: 5.6 A at 0 rad/s, target 2.0 A (limit 3.2 A) |
| targeted | [Low-side current sense, enable](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_low_side_enable.md) | 1 | `low_side_enable/ls_off0` | enable() with a target of 0 A: highest voltage [usual]: 0.747 V, true current up to 0.014 A (limit 0.600 V) |
| end-to-end | [tune (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_tune.md) | 412 | `phased/drone-magnetic-3pwm_cs-dc_current-cascade-sine-perfect-none` | p1 P1 iq 0 iq ripple_pp 0.04655 (dev 0.01102) +2 more |
| end-to-end | [velocity (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_velocity.md) | 19 | `phased/gimbal-magnetic-3pwm-estimated_current-cascade-sine-perfect-none` | p3 P3 v 5 speed settling_time 0.27 (dev 0.09599) |
| end-to-end | [tune (magnetic_analog)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_tune.md) | 7 | `phased/drone-magnetic_analog-3pwm_cs-voltage-cascade_ff-svpwm-motor_values-none` | p1 P1 iq 0 iq ripple_pp 0.03632 (dev 0.001281) +3 more |
| end-to-end | [tune (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_tune.md) | 6 | `phased/gimbal-magnetic_i2c-3pwm_cs-dc_current-nocascade-sine-adc_16bit-none` | p0 P1 iq step iq ripple_pp 0.01139 (dev 0.005237) +3 more |
| end-to-end | [tune (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_tune.md) | 6 | `phased/drone-magnetic_pwm-3pwm_cs-dc_current-nocascade-svpwm-adc_16bit-none` | p1 P1 iq 0 iq abs_mean_error 0.00288 (dev 0.0003855) |
| end-to-end | [torque (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_torque.md) | 2 | `phased/nema17-encoder-hybrid_cs-dc_current-cascade-svpwm-perfect-none` | p2 P2 dc_current 0.3 iq: never settled within 0.035 of 0.3 +1 more |
| end-to-end | [angle (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_angle.md) | 1 | `phased/nema17_load-magnetic-4pwm-estimated_current-cascade_ff-sine-slow_mcu-none` | p9 P4 move -3 angle ripple_pp 0.06841 (dev 0.002677) +1 more |
| end-to-end | [torque (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_torque.md) | 1 | `phased/nema17_load-magnetic-hybrid_cs_bc-voltage-cascade_ff-sine-sense_errors-none` | p4 P2 voltage 0 iq ripple_pp 0.04257 (dev 3.05e-113) +2 more |
| end-to-end | [velocity (observer)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_velocity.md) | 1 | `phased/hub-observer-3pwm_cs-dc_current-cascade-svpwm-dead_time-none` | p2 P3 v 4.5 speed settling_time 0.069 (dev 0.056) |
| low-side | [tune (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_tune.md) | 156 | `phased/drone-magnetic-3pwm_cs-dc_current-cascade-sine-perfect-none` | p1 P1 iq 0 iq ripple_pp 0.05203 (dev 0.003104) +2 more |
| low-side | [angle (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_angle.md) | 10 | `phased/gimbal_light-hall_smooth-3pwm_cs-dc_current-cascade-sine-perfect-none` | p11 P4 move -6.2832 angle: never settled within 0.238 of -5.186 |
| low-side | [tune (magnetic_analog)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_tune.md) | 5 | `phased/drone-magnetic_analog-3pwm_cs-voltage-cascade_ff-svpwm-motor_values-none` | p1 P1 iq 0 iq ripple_pp 0.0363 (dev 0.001246) +3 more |
| low-side | [tune (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_tune.md) | 4 | `phased/gimbal-magnetic_i2c-3pwm_cs-dc_current-nocascade-sine-adc_16bit-none` | p1 P1 iq 0 iq ripple_pp 0.0314 (dev 0.01111) +2 more |
| low-side | [tune (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_tune.md) | 4 | `phased/drone-magnetic_pwm-3pwm_cs-dc_current-nocascade-svpwm-adc_16bit-none` | p1 P1 iq 0 iq abs_mean_error 0.002801 (dev 0.0004285) |
| low-side | [velocity (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_velocity.md) | 2 | `phased/gimbal_light-magnetic-3pwm_cs-dc_current-nocascade-sine-sense_errors-none` | p7 P3 v 2 speed: never settled within 0.4 of 2 |
| low-side | [angle (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_angle.md) | 1 | `phased/drone-hall-3pwm_cs-voltage-cascade-svpwm-slow_mcu-none` | p9 P4 hold angle ripple_pp 0.3384 (dev 0.2733) +1 more |
| low-side | [angle (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_angle.md) | 1 | `phased/drone-magnetic-3pwm_cs-dc_current-cascade_ff-sine-dead_time-none` | p11 P4 move -6.2832 angle ripple_pp 0.0132 (dev 0.0027) |
| low-side | [velocity (observer)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_velocity.md) | 1 | `phased/gimbal_light-observer-3pwm_cs-voltage-cascade-sine-adc_10bit-none` | p1 P3 v 5 speed ripple_pp 0.1032 (dev 0.03317) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_hall_smooth.md) | 6 | `phased/gimbal-hall_smooth-3pwm_cs-dc_current-cascade_ff-sine-hall_errors-none` | failed on dev |
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_encoder.md) | 5 | `phased/nema17-encoder-4pwm_cs-dc_current-cascade-sine-sense_errors-none` | a part of it: tune |
| end-to-end | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_hall.md) | 2 | `phased/gimbal-hall-3pwm_cs-dc_current-cascade_ff-sine-sense_errors-none` | failed on dev |
| low-side | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_hall_smooth.md) | 3 | `phased/gimbal-hall_smooth-3pwm_cs-estimated_current-nocascade-svpwm-hall_errors-none` | failed on dev |
| low-side | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_hall.md) | 2 | `phased/drone-hall-3pwm_cs-dc_current-cascade-svpwm-perfect-none` | a part of it: limits |
| low-side | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_encoder.md) | 1 | `phased/gimbal-encoder-3pwm_cs-foc_current-nocascade-sine-sense_errors-none` | failed on dev |

## Files changed

- `src/common/base_classes/FOCMotor.cpp`
- `src/common/base_classes/FOCMotor.h`
- `src/common/lowpass_filter.cpp`
- `src/common/lowpass_filter.h`
- `src/common/pid.cpp`
- `src/common/pid.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 597 --phased`
