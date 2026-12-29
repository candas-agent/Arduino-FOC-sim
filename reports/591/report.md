# [#591](https://github.com/simplefoc/Arduino-FOC/pull/591) Return failure value on i2c read errors

By tschundler. Commit `63de6fb39c`, tested on 2026-12-29.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: pass

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/targeted.md) | 675 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/phased.md) | 1837 | 0 | 0 |

841 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [I2C sensor, faults](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/targeted_read_i2c_faults.md) | 1 | `read_i2c_faults/i2c_faults` | MagneticSensorI2C: a reading that the chip does not answer is taken for the largest angle (the two bytes read as -1), currWireError is set but not used: the angle jumps for one reading, and one turn is lost for good when it happens around 0.2 turn |

## Files changed

- `src/sensors/MagneticSensorI2C.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 591 --phased`
