# [#488](https://github.com/simplefoc/Arduino-FOC/pull/488) Fix issue with angle wrap-around

By rengels. Commit `3a4728f0e7`, tested on 2026-12-24.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/34f2207f1c3e221eef9c13700fed6205a85fa4ab/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/34f2207f1c3e221eef9c13700fed6205a85fa4ab/docs/targeted.md) | 628 | 1 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/34f2207f1c3e221eef9c13700fed6205a85fa4ab/docs/phased.md) | 1837 | 0 | 0 |

844 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [PWM sensor](https://github.com/candas-agent/Arduino-FOC-sim/blob/34f2207f1c3e221eef9c13700fed6205a85fa4ab/docs/tests/targeted_read_pwm.md) | 1 | `read_pwm/interrupts1_mp_freq920` | PWM, constructor with the frequency: speed turning forward [920 Hz]: mean 4.6761 turn/s, largest 5.39, true 4.6000 |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [I2C sensor, faults](https://github.com/candas-agent/Arduino-FOC-sim/blob/34f2207f1c3e221eef9c13700fed6205a85fa4ab/docs/tests/targeted_read_i2c_faults.md) | 1 | `read_i2c_faults/i2c_faults` | a part of it: I2C: angle afterwards [one reading not answered] |

## Files changed

- `src/common/base_classes/Sensor.cpp`
- `src/common/base_classes/Sensor.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 488 --phased`
