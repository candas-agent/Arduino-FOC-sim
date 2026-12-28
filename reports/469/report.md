# [#469](https://github.com/simplefoc/Arduino-FOC/pull/469) Fix hall sensor velocity estimation

By ahughesattomra. Commit `248f9fea2c`, tested on 2026-12-28.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/README.md) | 878 | 0 | 2 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/targeted.md) | 675 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/phased.md) | 1837 | 1 | 5 |

685 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| end-to-end | [angle (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/step_angle.md) | 1 | `phased/drone-hall_smooth-3pwm_cs-foc_current-cascade_ff-sine-motor_values-none` | p10 P4 move 6.2832 angle ripple_rms 0.01731 (dev 0) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_hall.md) | 1 | `angle_hall/gimbal_load/half@dead_time` | failed on dev |
| examples | [fuzz](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/fuzz.md) | 1 | `fuzz/edge_hub_hall/29` | failed on dev |
| targeted | [Position and speed of the sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/targeted_sensors.md) | 1 | `sensors/hall` | a part of it: Hall: speed [long standstill], Hall, no interrupts: speed [long standstill] |
| end-to-end | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/sensor_hall_smooth.md) | 4 | `phased/drone-hall_smooth-3pwm_cs-dc_current-cascade_ff-svpwm-hall_errors-none` | failed on dev |
| end-to-end | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/sensor_hall.md) | 1 | `phased/drone-hall-3pwm-voltage-cascade_ff-sine-hall_errors-none` | failed on dev |

## Files changed

- `src/sensors/HallSensor.cpp`
- `src/sensors/HallSensor.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 469 --phased`
