# [#621](https://github.com/simplefoc/Arduino-FOC/pull/621) Guard trapezoidal sector bounds/nonfinite angles and fix Commander M# GET, target parsing, and framing

By AdoHaha. Commit `d765096852`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 0 | 2 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/low_side.md) | 773 | 0 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Extreme values and accuracy](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_extremes.md) | 1 | `extremes/extreme_modulation` | a part of it: Trapezoid_120, extreme angle [negative], Trapezoid_150, extreme angle [negative] |
| targeted | [Monitoring and commands](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_serial.md) | 1 | `serial/motor_commands` | a part of it: Commander, monitoring: decimals read [usual] |

## Files changed

- `src/BLDCMotor.cpp`
- `src/common/foc_utils.cpp`
- `src/communication/Commander.cpp`
- `src/communication/Commander.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 621 --phased`
