# [#469](https://github.com/simplefoc/Arduino-FOC/pull/469) Fix hall sensor velocity estimation

By ahughesattomra. Commit `248f9fea2c`, tested on 2026-12-26.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/targeted.md) | 673 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/phased.md) | 1837 | 0 | 6 |

687 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Position and speed of the sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/targeted_sensors.md) | 1 | `sensors/hall` | a part of it: Hall: speed [long standstill], Hall, no interrupts: speed [long standstill] |
| end-to-end | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_hall_smooth.md) | 4 | `phased/gimbal-hall_smooth-3pwm_cs-estimated_current-nocascade-svpwm-hall_errors-none` | failed on dev |
| end-to-end | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/sensor_hall.md) | 2 | `phased/drone-hall-3pwm_cs-dc_current-cascade-sine-motor_values-none` | a part of it: limits |

## Files changed

- `src/sensors/HallSensor.cpp`
- `src/sensors/HallSensor.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 469 --phased`
