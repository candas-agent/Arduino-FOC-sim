# [#488](https://github.com/simplefoc/Arduino-FOC/pull/488) Fix issue with angle wrap-around

By rengels. Commit `3a4728f0e7`, tested on 2026-12-28.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/README.md) | 878 | 0 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/targeted.md) | 675 | 1 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/phased.md) | 1837 | 0 | 0 |

840 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [PWM sensor](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/targeted_read_pwm.md) | 1 | `read_pwm/interrupts1_mp_freq920` | PWM, constructor with the frequency: speed turning forward [920 Hz]: mean 4.6761 turn/s, largest 5.39, true 4.6000 |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_hall.md) | 1 | `angle_hall/gimbal_load/half@dead_time` | failed on dev |
| targeted | [I2C sensor, faults](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/targeted_read_i2c_faults.md) | 1 | `read_i2c_faults/i2c_faults` | a part of it: I2C: angle afterwards [one reading not answered] |

## Files changed

- `src/common/base_classes/Sensor.cpp`
- `src/common/base_classes/Sensor.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 488 --phased`
