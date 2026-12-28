# [#579](https://github.com/simplefoc/Arduino-FOC/pull/579) fix(magnetic sensor i2c): mask and shift the left-aligned LSB bits correctly

By stijncarelsbergh. Commit `69f2ce645d`, tested on 2026-12-28.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/README.md) | 878 | 0 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/targeted.md) | 675 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/phased.md) | 1837 | 0 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_hall.md) | 1 | `angle_hall/gimbal_load/half@dead_time` | failed on dev |
| targeted | [I2C sensor](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/targeted_read_i2c.md) | 1 | `read_i2c/MT6701` | MagneticSensorI2C constructor with lsb_right_aligned = false (MT6701 written with its own values): the mask of the low byte is not moved to the bits it should keep, 2 of the 6 low bits are lost (simplefoc/Arduino-FOC#402). The preset MT6701_I2C is right |

## Files changed

- `src/sensors/MagneticSensorI2C.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 579 --phased`
