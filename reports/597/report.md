# [#597](https://github.com/simplefoc/Arduino-FOC/pull/597) Share timestep value for all of move() and loopFOC()

By Moddingear. Commit `188fe0ab7a`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/README.md) | 877 | 185 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/targeted.md) | 619 | 67 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/phased.md) | 1837 | 476 | 10 |

224 of the 877 simulations of the examples give exactly the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [velocity_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/velocity_magnetic.md) | 61 | `velocity_magnetic/gimbal/fast` | p0 start speed settling_time 0.04598 (dev 0.000986) +1 more |
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/angle_hall.md) | 28 | `angle_hall/gimbal/half` | p0 start angle settling_time 0.65 (dev 0.023) |
| examples | [startup_hub_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/startup_gimbal_magnetic.md) | 13 | `startup_hub_magnetic/alignment` | p0 start speed ripple_pp 3.883 (dev 3.369) |
| examples | [angle_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/angle_encoder.md) | 12 | `angle_encoder/gimbal_light/half` | p0 start angle settling_time 0.076 (dev 0) +2 more |
| examples | [angle_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/angle_magnetic.md) | 12 | `angle_magnetic/gimbal_light/small` | p0 start angle ripple_pp 0.2203 (dev 0.1795) |
| examples | [startup_drone_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/startup_gimbal_magnetic.md) | 10 | `startup_drone_magnetic/alignment` | p0 start speed ripple_pp 37.8 (dev 33.7) |
| examples | [stepper_current_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/stepper_current_encoder.md) | 8 | `stepper_current_encoder/nema17_load/small@adc_16bit` | p2 T-0.05 iq ripple_pp 0.0251 (dev 0.01679) |
| examples | [velocity_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/velocity_encoder.md) | 4 | `velocity_encoder/gimbal/ramp@bemf_harmonics` | p3 ramp to 0 speed ripple_pp 0.404 (dev 0.3383) |
| examples | [velocity_i2c](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/velocity_i2c.md) | 4 | `velocity_i2c/gimbal_light/ramp` | p0 start speed settling_time 0.02419 (dev 0.000191) +4 more |
| examples | [velocity_pwm](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/velocity_pwm.md) | 4 | `velocity_pwm/gimbal_light/ramp` | p1 ramp to 30 speed: never settled within 1.8 of 30 +3 more |
| examples | [fuzz](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/fuzz.md) | 3 | `fuzz/edge_hub_hall/29` | overcurrent (peak 21.8087) |
| examples | [stepper_velocity_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/stepper_velocity_encoder.md) | 3 | `stepper_velocity_encoder/nema17_load/ramp_10@motor_values` | p3 ramp to 0 speed ripple_pp 1.166 (dev 0.2546) +3 more |
| examples | [velocity_analog](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/velocity_analog.md) | 3 | `velocity_analog/gimbal_light/ramp` | p0 start speed settling_time 0.02377 (dev 0.000775) +1 more |
| examples | [velocity_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/velocity_hall.md) | 3 | `velocity_hall/gimbal/fast@hall_errors` | p3 T0 speed settling_time 0.236 (dev 0.147) |
| examples | [current_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/current_encoder.md) | 2 | `current_encoder/gimbal_load/small@sense_errors` | p0 start iq settling_time 0.117 (dev 0.005) +1 more |
| examples | [startup_drone_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/startup_gimbal_encoder.md) | 2 | `startup_drone_encoder/alignment` | p0 start speed iq_rms 0.3161 (dev 0.2292) +1 more |
| examples | [calibrated_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/calibrated_magnetic.md) | 1 | `calibrated_magnetic/off_centre_magnet` | p0 start speed: never settled within 0.3 of 0 |
| examples | [commander_cs_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/commander_cs_encoder.md) | 1 | `commander_cs_encoder/tune_current` | p4 M0 speed settling_time 0.441 (dev 0.33) +1 more |
| examples | [encoder_500](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/encoder_500.md) | 1 | `encoder_500/gimbal_load/step` | p3 T0 speed iq_rms 0.02983 (dev 0.02031) |
| examples | [full_control_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/full_control_encoder.md) | 1 | `full_control_encoder/modes` | p4 A5 speed ripple_pp 1.027 (dev 0.9131) |
| examples | [hybrid_current_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/hybrid_openloop.md) | 1 | `hybrid_current_encoder/nema17_load/small@sense_errors` | p0 start iq settling_time 0.135 (dev 0) +1 more |
| examples | [motion_downsample](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/motion_downsample.md) | 1 | `motion_downsample/gimbal_load/ramp@hall_errors` | p3 ramp to 0 speed ripple_pp 0.5479 (dev 0.2985) +2 more |
| examples | [smoothing_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/smoothing_hall.md) | 1 | `smoothing_hall/velocity@hall_errors` | p5 S1 speed ripple_pp 0.2596 (dev 0.2053) |
| examples | [startup_drone_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/startup_gimbal_hall.md) | 1 | `startup_drone_hall/alignment` | p0 start speed ripple_pp 31.21 (dev 27.74) +5 more |
| examples | [startup_gimbal_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/startup_gimbal_magnetic.md) | 1 | `startup_gimbal_magnetic/alignment` | p0 start speed ripple_pp 11.25 (dev 9.441) |
| examples | [startup_gimbal_magnetic_cs](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/startup_gimbal_magnetic_cs.md) | 1 | `startup_gimbal_magnetic_cs/cs_realign_fr` | p0 start speed settling_time 0.09998 (dev 0.00099) |
| examples | [startup_hub_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/startup_gimbal_encoder.md) | 1 | `startup_hub_encoder/alignment` | p1 M5 speed ripple_pp 0.7049 (dev 0.5411) +3 more |
| examples | [startup_hub_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/startup_gimbal_hall.md) | 1 | `startup_hub_hall/alignment` | p2 M0 speed overshoot_pct 10.26 (dev 6.458) |
| examples | [stepper_full_control_magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/stepper_full_control_magnetic.md) | 1 | `stepper_full_control_magnetic/commander_params` | overcurrent (peak 4.63793) |
| targeted | [Rotor angle at power-up](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/targeted_start_angle.md) | 24 | `start_angle/drone/magnetic_th00` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.129 s, peak 28.453 |
| targeted | [Hall and motor wires](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/targeted_motor_wires_hall.md) | 12 | `motor_wires_hall/drone/ABC_ABC` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.126 s, peak 25.6511 |
| targeted | [Motor wires, magnetic sensor](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/targeted_motor_wires_magnetic.md) | 12 | `motor_wires_magnetic/drone/ABC_reversed0` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.129 s, peak 28.453 |
| targeted | [Current sense, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/targeted_current_sense_3.md) | 11 | `current_sense_2/gimbal/AB_AC_++` | torque current positive: target 0.300 A, true q 0.266, true d -0.028; read - true: q -0.000, d -0.001 (tolerance 0.033) |
| targeted | [Current sense, noisy readings](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/targeted_current_sense_noise.md) | 6 | `current_sense_noise/gimbal/cs_noise0.01_seed1` | torque current positive: target 0.300 A, true q 0.286, true d 0.051; read - true: q -0.001, d -0.001 (tolerance 0.036) |
| targeted | [6PWM driver, motor running](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/targeted_six_pwm_motor.md) | 2 | `six_pwm_motor/hub/hardware_Trapezoid_150` | monitor overcurrent: phase current above mon_i_max for mon_i_t: first at 4.132 s, peak 20.0557 |
| end-to-end | [tune (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_tune.md) | 396 | `phased/drone-magnetic-3pwm_cs-dc_current-cascade-sine-perfect-none` | fails in: tune |
| end-to-end | [velocity (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_velocity.md) | 29 | `phased/gimbal-magnetic-3pwm-estimated_current-cascade-sine-perfect-none` | fails in: velocity |
| end-to-end | [torque (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_torque.md) | 11 | `phased/gimbal-magnetic-3pwm_cs_abc-voltage-cascade-sine-slow_mcu-none` | fails in: torque |
| end-to-end | [tune (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_tune.md) | 7 | `phased/gimbal_light-encoder-3pwm_cs-foc_current-cascade_ff-svpwm-slow_mcu-none` | fails in: tune |
| end-to-end | [tune (magnetic_analog)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_tune.md) | 7 | `phased/drone-magnetic_analog-3pwm_cs-voltage-cascade_ff-svpwm-motor_values-none` | fails in: tune |
| end-to-end | [tune (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_tune.md) | 6 | `phased/gimbal-magnetic_i2c-3pwm_cs-dc_current-nocascade-sine-adc_16bit-none` | fails in: tune |
| end-to-end | [torque (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_torque.md) | 4 | `phased/gimbal-hall_smooth-3pwm_cs-dc_current-nocascade-svpwm-slow_mcu-none` | fails in: torque |
| end-to-end | [tune (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_tune.md) | 4 | `phased/gimbal-magnetic_pwm-3pwm_cs-estimated_current-nocascade-svpwm-perfect-none` | fails in: tune |
| end-to-end | [angle (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_angle.md) | 2 | `phased/drone-hall_smooth-3pwm-voltage-cascade-sine-perfect-none` | fails in: angle |
| end-to-end | [velocity (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_velocity.md) | 2 | `phased/gimbal_load-hall-3pwm-estimated_current-cascade_ff-svpwm-hall_errors-none` | fails in: velocity |
| end-to-end | [velocity (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_velocity.md) | 2 | `phased/gimbal_light-magnetic_pwm-3pwm_cs-foc_current-cascade-sine-sense_errors-none` | fails in: velocity |
| end-to-end | [velocity (observer)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_velocity.md) | 2 | `phased/drone-observer-3pwm_cs-estimated_current-cascade-sine-perfect-none` | fails in: velocity |
| end-to-end | [limits (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_limits.md) | 1 | `phased/hub-hall_smooth-3pwm_cs-dc_current-cascade_ff-svpwm-perfect-none` | fails in: limits |
| end-to-end | [start-up, spin-up (observer)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_sensor.md) | 1 | `phased/drone-observer-3pwm_cs-estimated_current-cascade-sine-adc_10bit-none` | fails in: start-up, spin-up |
| end-to-end | [torque (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_torque.md) | 1 | `phased/drone-magnetic_i2c-3pwm-estimated_current-nocascade-svpwm-perfect-none` | fails in: torque |
| end-to-end | [torque (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_torque.md) | 1 | `phased/drone-magnetic_pwm-3pwm_cs-dc_current-nocascade-svpwm-adc_16bit-none` | fails in: torque |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/sensor_hall_smooth.md) | 6 | `phased/gimbal-hall_smooth-3pwm_cs-dc_current-cascade_ff-sine-hall_errors-none` | failed on dev |
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/sensor_encoder.md) | 2 | `phased/nema17_load-encoder-hybrid_cs_abc-dc_current-cascade-svpwm-perfect-none` | failed on dev |
| end-to-end | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/sensor_hall.md) | 2 | `phased/gimbal-hall-3pwm_cs-dc_current-cascade_ff-sine-sense_errors-none` | failed on dev |

## Files changed

- `src/common/base_classes/FOCMotor.cpp`
- `src/common/base_classes/FOCMotor.h`
- `src/common/lowpass_filter.cpp`
- `src/common/lowpass_filter.h`
- `src/common/pid.cpp`
- `src/common/pid.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 597 --phased`
