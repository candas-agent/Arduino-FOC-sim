# [#536](https://github.com/simplefoc/Arduino-FOC/pull/536) fix: HybridStepper: center around supply voltage

By schnili. Commit `406dc48b1c`, tested on 2026-12-29.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: pass

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/README.md) | 878 | 1 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/targeted.md) | 675 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/low_side.md) | 773 | 0 | 0 |

833 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [full_control_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/full_control_encoder.md) | 1 | `full_control_hall/commander` | reply to ALU: unexpected reply 'Limits/ volt: 6.928' (expected /^Limits\/ volt: 12\.000\s*$/) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [hybrid_voltage_limit](https://github.com/candas-agent/Arduino-FOC-sim/blob/c2a2f76642f6114036170b786693061fcfd08ffe/docs/tests/hybrid_openloop.md) | 1 | `hybrid_voltage_limit/top_speed` | failed on dev |

## Files changed

- `src/BLDCMotor.h`
- `src/HybridStepperMotor.cpp`
- `src/HybridStepperMotor.h`
- `src/StepperMotor.h`
- `src/common/base_classes/FOCDriver.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 536 --phased`
