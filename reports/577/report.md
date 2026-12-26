# [#577](https://github.com/simplefoc/Arduino-FOC/pull/577) fix(hall sensor): initialise the state and don't fake a rotation at start-up

By stijncarelsbergh. Commit `e2990da046`, tested on 2026-12-26.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/README.md) | 877 | 29 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/targeted.md) | 673 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/phased.md) | 1837 | 15 | 10 |

683 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/angle_hall.md) | 28 | `angle_hall/gimbal/half` | p0 start angle settling_time 0.06 (dev 0.023) |
| examples | [trapezoid_150](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/trapezoid_150.md) | 1 | `trapezoid_150/gimbal_load/slow@cogging` | p3 T0 speed settling_time 0.202 (dev 0.098) |
| end-to-end | [velocity (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_velocity.md) | 8 | `phased/gimbal-hall-3pwm_cs-dc_current-cascade-sine-perfect-none` | 3 velocity mean speed -10 -0.2368 (limit 0.2) |
| end-to-end | [angle (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/step_angle.md) | 7 | `phased/gimbal_load-hall-3pwm_cs-dc_current-cascade-sine-perfect-none` | p11 P4 move -6.2832 angle ripple_pp 0.3823 (dev 0.03435) +1 more |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Position and speed of the sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_sensors.md) | 1 | `sensors/hall` | a part of it: Hall: position [power-up] |
| end-to-end | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_hall_smooth.md) | 9 | `phased/gimbal-hall_smooth-3pwm_cs-dc_current-cascade_ff-sine-hall_errors-none` | failed on dev |
| end-to-end | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_hall.md) | 1 | `phased/gimbal-hall-3pwm_cs_bc-estimated_current-cascade-svpwm-hall_errors-none` | failed on dev |

## Files changed

- `src/sensors/HallSensor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 577 --phased`
