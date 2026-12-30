# [#597](https://github.com/simplefoc/Arduino-FOC/pull/597) Share timestep value for all of move() and loopFOC()

By Moddingear. Commit `188fe0ab7a`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/README.md) | 878 | 107 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/targeted.md) | 1177 | 82 | 4 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/phased.md) | 1837 | 462 | 10 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/low_side.md) | 773 | 171 | 6 |

221 of the 847 simulations of the examples compared give the same numbers as dev.

1 of the 171 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [velocity_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/velocity_magnetic.md) | 41 | `velocity_magnetic/gimbal/fast` | p0 start speed settling_time 0.04598 (dev 0.000986) |
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/angle_hall.md) | 28 | `angle_hall/gimbal/half` | p0 start angle settling_time 0.65 (dev 0.023) |
| examples | [angle_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/angle_encoder.md) | 12 | `angle_encoder/gimbal_light/half` | p0 start angle settling_time 0.076 (dev 0) |
| examples | [angle_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/angle_magnetic.md) | 4 | `angle_magnetic/gimbal_light/small@dead_time` | p0 start angle settling_time 0.104 (dev 0.06999) |
| examples | [velocity_i2c](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/velocity_i2c.md) | 4 | `velocity_i2c/gimbal_light/ramp` | p0 start speed settling_time 0.02419 (dev 0.000191) |
| examples | [velocity_analog](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/velocity_analog.md) | 3 | `velocity_analog/gimbal_light/ramp` | p0 start speed settling_time 0.02377 (dev 0.000772) +1 more |
| examples | [velocity_pwm](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/velocity_pwm.md) | 3 | `velocity_pwm/gimbal_light/slow` | p0 start speed settling_time 0.02332 (dev 0.000322) |
| examples | [current_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/current_encoder.md) | 2 | `current_encoder/gimbal_load/small@sense_errors` | p0 start iq settling_time 0.117 (dev 0.005) +1 more |
| examples | [stepper_current_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/stepper_current_encoder.md) | 2 | `stepper_current_encoder/nema17_load/small@sense_errors` | p0 start iq settling_time 0.361 (dev 0.007) |
| examples | [calibrated_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/calibrated_magnetic.md) | 1 | `calibrated_magnetic/off_centre_magnet` | p0 start speed: never settled within 0.3 of 0 |
| examples | [fuzz](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/fuzz.md) | 1 | `fuzz/edge_hub_hall/8` | overcurrent (peak 4.90997) |
| examples | [hybrid_current_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/hybrid_openloop.md) | 1 | `hybrid_current_encoder/nema17_load/small@sense_errors` | p0 start iq settling_time 0.137 (dev 0) |
| examples | [mxlemming_hub](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/mxlemming_hub.md) | 1 | `mxlemming_hub/velocity@motor_values` | p2 AC1 speed settling_time 0.027 (dev 0.000999) |
| examples | [startup_drone_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/startup_gimbal_hall.md) | 1 | `startup_drone_hall/alignment` | p0 start speed iq_rms 0.3462 (dev 0.242) |
| examples | [startup_gimbal_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/startup_gimbal_magnetic.md) | 1 | `startup_gimbal_magnetic/alignment` | p0 start speed ripple_pp 11.25 (dev 9.436) |
| examples | [startup_hub_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/startup_gimbal_magnetic.md) | 1 | `startup_hub_magnetic/alignment` | p0 start speed ripple_pp 3.871 (dev 3.356) |
| examples | [stepper_full_control_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/stepper_full_control_magnetic.md) | 1 | `stepper_full_control_magnetic/commander_params` | overcurrent (peak 4.76984) |
| targeted | [Rotor angle at power-up](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_start_angle.md) | 24 | `start_angle/drone/magnetic_th00` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.129 s, peak 28.4559 |
| targeted | [Hall and motor wires](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_motor_wires_hall.md) | 12 | `motor_wires_hall/drone/ABC_ABC` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.126 s, peak 25.6702 |
| targeted | [Motor wires, magnetic sensor](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_motor_wires_magnetic.md) | 12 | `motor_wires_magnetic/drone/ABC_reversed0` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.129 s, peak 28.4559 |
| targeted | [Current sense, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_current_sense_3.md) | 11 | `current_sense_2/gimbal/AB_AC_++` | torque current positive: target 0.300 A, true q 0.266, true d -0.029; read - true: q -0.000, d -0.000 (tolerance 0.033) |
| targeted | [Current sense, low side](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_current_sense_low_side.md) | 8 | `current_sense_low_side/gimbal/ABC_+++` | torque current positive: target 0.300 A, true q 0.296, true d -0.038; read - true: q -0.003, d -0.000 (tolerance 0.033) |
| targeted | [Current sense, noisy readings](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_current_sense_noise.md) | 6 | `current_sense_noise/gimbal/cs_noise0.01_seed1` | torque current positive: target 0.300 A, true q 0.286, true d 0.050; read - true: q -0.001, d -0.000 (tolerance 0.036) |
| targeted | [Two motors on one STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_two_motors.md) | 4 | `stm32_two_motors/f446_TIM1_TIM4` | TIM1 and TIM4: closed loop, motor 2 [F446]: true current at most 1.609 A away from its target (1 A) |
| targeted | [6PWM driver, motor running](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_six_pwm_motor.md) | 2 | `six_pwm_motor/hub/hardware_Trapezoid_150` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.132 s, peak 20.0465 |
| targeted | [Low-side current sense, top speed](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_low_side_top_speed.md) | 2 | `low_side_top_speed/wheel_top_speed` | highest true current [usual]: 5.6 A at 0 rad/s, target 2.0 A (limit 3.2 A) |
| targeted | [Low-side current sense, enable](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_low_side_enable.md) | 1 | `low_side_enable/ls_off0` | enable() with a target of 0 A: highest voltage [usual]: 0.747 V, true current up to 0.014 A (limit 0.600 V) |
| end-to-end | [tune (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_tune.md) | 408 | `phased/drone-magnetic-3pwm_cs-dc_current-cascade-sine-perfect-none` | p1 P1 iq 0 iq ripple_pp 0.04658 (dev 0.01106) +1 more |
| end-to-end | [velocity (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_velocity.md) | 26 | `phased/gimbal-magnetic-3pwm-estimated_current-cascade-sine-perfect-none` | p3 P3 v 5 speed settling_time 0.271 (dev 0.09599) |
| end-to-end | [tune (magnetic_analog)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_tune.md) | 7 | `phased/drone-magnetic_analog-3pwm_cs-voltage-cascade_ff-svpwm-motor_values-none` | p1 P1 iq 0 iq ripple_pp 0.03648 (dev 0.001286) +3 more |
| end-to-end | [velocity (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_velocity.md) | 7 | `phased/drone-encoder-3pwm-estimated_current-nocascade-svpwm-cogging-none` | p6 P3 v 0 speed settling_time 0.1809 (dev 0.0509) +1 more |
| end-to-end | [tune (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_tune.md) | 6 | `phased/drone-magnetic_pwm-3pwm_cs-dc_current-nocascade-svpwm-adc_16bit-none` | p1 P1 iq 0 iq abs_mean_error 0.003656 (dev 0.0005114) |
| end-to-end | [tune (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_tune.md) | 5 | `phased/gimbal-magnetic_i2c-3pwm_cs-dc_current-nocascade-sine-adc_16bit-none` | p1 P1 iq 0 iq ripple_pp 0.03505 (dev 0.01557) +2 more |
| end-to-end | [torque (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_torque.md) | 1 | `phased/nema17_load-magnetic-hybrid_cs_bc-voltage-cascade_ff-sine-sense_errors-none` | p4 P2 voltage 0 iq ripple_pp 0.04219 (dev 3.596e-113) +2 more |
| end-to-end | [velocity (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_velocity.md) | 1 | `phased/gimbal_light-hall-3pwm_cs-foc_current-cascade_ff-sine-adc_10bit-none` | 3 velocity mean speed 2 -0.2606 (limit 0.15) |
| end-to-end | [velocity (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_velocity.md) | 1 | `phased/hub-magnetic_i2c-3pwm_cs-dc_current-cascade_ff-sine-dead_time-none` | p5 P3 v 3 speed settling_time 0.3412 (dev 0.1772) +1 more |
| low-side | [tune (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_tune.md) | 152 | `phased/drone-magnetic-3pwm_cs-dc_current-cascade-sine-perfect-none` | p1 P1 iq 0 iq ripple_pp 0.04659 (dev 0.01101) +1 more |
| low-side | [tune (magnetic_analog)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_tune.md) | 5 | `phased/drone-magnetic_analog-3pwm_cs-voltage-cascade_ff-svpwm-motor_values-none` | p1 P1 iq 0 iq ripple_pp 0.03646 (dev 0.00126) +1 more |
| low-side | [velocity (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_velocity.md) | 5 | `phased/gimbal_light-magnetic-3pwm_cs-dc_current-nocascade-svpwm-dead_time-none` | p5 P3 v 5 speed settling_time 0.982 (dev 0.4) |
| low-side | [tune (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_tune.md) | 3 | `phased/gimbal-magnetic_i2c-3pwm_cs-dc_current-nocascade-sine-adc_16bit-none` | p1 P1 iq 0 iq ripple_pp 0.03736 (dev 0.01396) +2 more |
| low-side | [tune (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_tune.md) | 2 | `phased/drone-magnetic_pwm-3pwm_cs-dc_current-nocascade-svpwm-adc_16bit-none` | p1 P1 iq 0 iq abs_mean_error 0.003835 (dev 0.0003954) |
| low-side | [velocity (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_velocity.md) | 2 | `phased/gimbal_light-magnetic_pwm-3pwm_cs-foc_current-cascade-sine-sense_errors-none` | p5 P3 v 5 speed settling_time 1.046 (dev 0.3593) |
| low-side | [start-up, spin-up (observer)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_sensor.md) | 1 | `phased/gimbal_load-observer-3pwm_cs-voltage-cascade-sine-sense_errors-none` | p0 prologue loop closed speed settling_time 0.297 (dev 0.224) |
| low-side | [velocity (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/step_velocity.md) | 1 | `phased/hub-magnetic_i2c-3pwm_cs-dc_current-cascade_ff-sine-dead_time-none` | p5 P3 v 3 speed settling_time 0.3412 (dev 0.1762) +1 more |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [velocity_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/velocity_hall.md) | 1 | `velocity_hall/gimbal/step@slow_mcu` | failures in 20 varied runs, dev and this version: p3 T0 speed 12 / 1 |
| targeted | [Two motors on one STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_two_motors.md) | 4 | `stm32_two_motors/f746_TIM2_TIM4` | a part of it: TIM2 and TIM4: closed loop, motor 1 [F746], TIM2 and TIM4: closed loop, motor 2 [F746] |
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/sensor_encoder.md) | 5 | `phased/nema17-encoder-4pwm_cs-dc_current-cascade-sine-sense_errors-none` | a part of it: tune |
| end-to-end | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/sensor_hall_smooth.md) | 3 | `phased/drone-hall_smooth-3pwm-estimated_current-nocascade-sine-hall_errors-none` | failed on dev |
| end-to-end | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/sensor_hall.md) | 2 | `phased/gimbal-hall-3pwm_cs-dc_current-cascade_ff-sine-sense_errors-none` | failed on dev |
| low-side | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/sensor_hall_smooth.md) | 3 | `phased/gimbal_light-hall_smooth-3pwm_cs-dc_current-cascade-svpwm-perfect-none` | failed on dev |
| low-side | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/sensor_hall.md) | 2 | `phased/hub-hall-3pwm_cs-dc_current-cascade-sine-perfect-none` | a part of it: angle |
| low-side | [magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/sensor_magnetic.md) | 1 | `phased/gimbal_light-magnetic-3pwm_cs-dc_current-nocascade-sine-sense_errors-none` | a part of it: tune |

## Files changed

- `src/common/base_classes/FOCMotor.cpp`
- `src/common/base_classes/FOCMotor.h`
- `src/common/lowpass_filter.cpp`
- `src/common/lowpass_filter.h`
- `src/common/pid.cpp`
- `src/common/pid.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 597 --phased`
