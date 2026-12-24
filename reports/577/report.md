# [#577](https://github.com/simplefoc/Arduino-FOC/pull/577) fix(hall sensor): initialise the state and don't fake a rotation at start-up

By stijncarelsbergh. Commit `e2990da046`, tested on 2026-12-24.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/README.md) | 877 | 45 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/targeted.md) | 628 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/phased.md) | 1837 | 48 | 10 |

683 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/angle_hall.md) | 28 | `angle_hall/gimbal/half` | p0 start angle settling_time 0.06 (dev 0.023) |
| examples | [fuzz](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/fuzz.md) | 4 | `fuzz/edge_hub_hall/12` | overcurrent (peak 5.89374) |
| examples | [motion_downsample](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/motion_downsample.md) | 3 | `motion_downsample/gimbal_load/ramp@hall_errors` | p3 ramp to 0 speed settling_time 0.401 (dev 0.135) +1 more |
| examples | [velocity_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/velocity_hall.md) | 3 | `velocity_hall/gimbal/step@hall_errors` | p3 T0 speed settling_time 0.264 (dev 0.149) +1 more |
| examples | [trapezoid_150](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/trapezoid_150.md) | 2 | `trapezoid_150/gimbal_load/slow@cogging` | p3 T0 speed settling_time 0.202 (dev 0.098) |
| examples | [edge_hub_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/edge_hub_hall.md) | 1 | `edge_hub_hall/limits` | p3 M0 speed ripple_pp 0.3783 (dev 0.2837) +1 more |
| examples | [full_control_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/full_control_encoder.md) | 1 | `full_control_hall/modes` | p1 A0 angle settling_time 0.251 (dev 0.099) +2 more |
| examples | [phase_resistance](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/phase_resistance.md) | 1 | `phase_resistance/gimbal_load/fast@slow_mcu` | p3 T0 speed ripple_pp 0.3626 (dev 0.2941) |
| examples | [startup_drone_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/startup_gimbal_hall.md) | 1 | `startup_drone_hall/alignment` | p0 start speed ripple_pp 37.72 (dev 27.74) +2 more |
| examples | [startup_hub_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/startup_gimbal_hall.md) | 1 | `startup_hub_hall/alignment` | p2 M0 speed settling_time 0.09801 (dev 0.04701) +1 more |
| end-to-end | [torque (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/step_torque.md) | 21 | `phased/drone-hall_smooth-3pwm_cs-dc_current-cascade-sine-perfect-none` | p4 P2 dc_current 0 iq ripple_pp 0.01861 (dev 0.0002107) |
| end-to-end | [angle (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/step_angle.md) | 9 | `phased/gimbal-hall-3pwm_cs_ac-dc_current-cascade-svpwm-motor_values-none` | p10 P4 move 6.2832 angle settling_time 0.685 (dev 0.555) +4 more |
| end-to-end | [velocity (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/step_velocity.md) | 9 | `phased/gimbal-hall-3pwm_cs-dc_current-cascade-sine-perfect-none` | 3 velocity mean speed -10 -0.2368 (limit 0.2) |
| end-to-end | [angle (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/step_angle.md) | 6 | `phased/gimbal-hall_smooth-3pwm_cs-dc_current-cascade-svpwm-perfect-none` | p10 P4 move 6.2832 angle ripple_rms 0.06065 (dev 0.044) |
| end-to-end | [ff (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/step_ff.md) | 2 | `phased/drone-hall_smooth-3pwm_cs-foc_current-cascade_ff-svpwm-perfect-none` | p12 P5 before angle ripple_pp 0.0718 (dev 0.0034) +1 more |
| end-to-end | [tune (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/step_tune.md) | 1 | `phased/drone-hall-3pwm_cs-voltage-cascade-svpwm-slow_mcu-none` | p1 P1 iq 0 iq ripple_pp 0.01395 (dev 0.006619) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/sensor_hall_smooth.md) | 8 | `phased/gimbal-hall_smooth-3pwm_cs-dc_current-cascade_ff-sine-hall_errors-none` | failed on dev |
| end-to-end | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/sensor_hall.md) | 2 | `phased/gimbal-hall-3pwm_cs_bc-estimated_current-cascade-svpwm-hall_errors-none` | failed on dev |

## Files changed

- `src/sensors/HallSensor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 577 --phased`
