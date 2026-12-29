# [#488](https://github.com/simplefoc/Arduino-FOC/pull/488) Fix issue with angle wrap-around

By rengels. Commit `3a4728f0e7`, tested on 2026-12-29.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/targeted.md) | 675 | 1 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/phased.md) | 1837 | 0 | 0 |

840 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [PWM sensor](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/targeted_read_pwm.md) | 1 | `read_pwm/interrupts1_mp_freq920` | PWM, constructor with the frequency: speed turning forward [920 Hz]: mean 4.6761 turn/s, largest 5.39, true 4.6000 |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [I2C sensor, faults](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/targeted_read_i2c_faults.md) | 1 | `read_i2c_faults/i2c_faults` | a part of it: I2C: angle afterwards [one reading not answered] |

## Files changed

- `src/common/base_classes/Sensor.cpp`
- `src/common/base_classes/Sensor.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 488 --phased`
