# [#579](https://github.com/simplefoc/Arduino-FOC/pull/579) fix(magnetic sensor i2c): mask and shift the left-aligned LSB bits correctly

By stijncarelsbergh. Commit `69f2ce645d`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/targeted.md) | 619 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/phased.md) | 1837 | 0 | 0 |

877 of the 877 simulations of the examples give exactly the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [I2C sensor](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/targeted_read_i2c.md) | 1 | `read_i2c/MT6701` | MagneticSensorI2C constructor with lsb_right_aligned = false (MT6701 written with its own values): the mask of the low byte is not moved to the bits it should keep, 2 of the 6 low bits are lost (simplefoc/Arduino-FOC#402). The preset MT6701_I2C is right |

## Files changed

- `src/sensors/MagneticSensorI2C.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 579 --phased`
