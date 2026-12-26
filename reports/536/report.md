# [#536](https://github.com/simplefoc/Arduino-FOC/pull/536) fix: HybridStepper: center around supply voltage

By schnili. Commit `406dc48b1c`, tested on 2026-12-26.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: pass

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/README.md) | 877 | 1 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/targeted.md) | 673 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/low_side.md) | 773 | 0 | 0 |

837 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [full_control_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/full_control_encoder.md) | 1 | `full_control_hall/commander` | reply to ALU: unexpected reply 'Limits/ volt: 6.928' (expected /^Limits\/ volt: 12\.000\s*$/) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [hybrid_voltage_limit](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/hybrid_openloop.md) | 1 | `hybrid_voltage_limit/top_speed` | failed on dev |

## Files changed

- `src/BLDCMotor.h`
- `src/HybridStepperMotor.cpp`
- `src/HybridStepperMotor.h`
- `src/StepperMotor.h`
- `src/common/base_classes/FOCDriver.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 536 --phased`
