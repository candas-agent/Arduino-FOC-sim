# [#618](https://github.com/simplefoc/Arduino-FOC/pull/618) Make characteriseMotor(voltage) virtual and guard tuneCurrentController/inductance cycles against NaN and uninit

By AdoHaha. Commit `d0a2341387`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/c0c0fce9eb1472f1193cefb26f2405f42e8d0d11/docs/tests/README.md) | 878 | 0 | 2 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/c0c0fce9eb1472f1193cefb26f2405f42e8d0d11/docs/targeted.md) | 1189 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/c0c0fce9eb1472f1193cefb26f2405f42e8d0d11/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/c0c0fce9eb1472f1193cefb26f2405f42e8d0d11/docs/tests/low_side.md) | 773 | 0 | 0 |

839 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [commander_cs_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/c0c0fce9eb1472f1193cefb26f2405f42e8d0d11/docs/tests/commander_cs_encoder.md) | 2 | `commander_cs_encoder/tune_current_bad_bandwidth` | failed on dev |
| targeted | [Monitoring and commands](https://github.com/candas-agent/Arduino-FOC-sim/blob/c0c0fce9eb1472f1193cefb26f2405f42e8d0d11/docs/tests/targeted_serial.md) | 1 | `serial/measure` | Commander, `MFP` calls characteriseMotor() with the factor 1.5 of a BLDC motor for every motor: a stepper motor, whose own function uses 1, gets a resistance a third too low |

## Files changed

- `src/BLDCMotor.h`
- `src/HybridStepperMotor.h`
- `src/StepperMotor.h`
- `src/common/base_classes/FOCMotor.cpp`
- `src/common/base_classes/FOCMotor.h`
- `src/communication/Commander.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 618 --phased`
