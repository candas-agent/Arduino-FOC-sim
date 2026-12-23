# [#536](https://github.com/simplefoc/Arduino-FOC/pull/536) fix: HybridStepper: center around supply voltage

By schnili. Commit `406dc48b1c`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: pass

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/README.md) | 877 | 2 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/targeted.md) | 619 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/phased.md) | 1837 | 0 | 0 |

868 of the 877 simulations of the examples give exactly the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [full_control_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/full_control_encoder.md) | 1 | `full_control_encoder/modes` | p6 A0 speed settling_time 0.113 (dev 0.079) |
| examples | [full_control_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/full_control_encoder.md) | 1 | `full_control_hall/commander` | reply to ALU: unexpected reply 'Limits/ volt: 6.928' (expected /^Limits\/ volt: 12\.000\s*$/) |

## What fails on dev and passes with this change

Nothing.

## Files changed

- `src/BLDCMotor.h`
- `src/HybridStepperMotor.cpp`
- `src/HybridStepperMotor.h`
- `src/StepperMotor.h`
- `src/common/base_classes/FOCDriver.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 536 --phased`
