# [#472](https://github.com/simplefoc/Arduino-FOC/pull/472) Fix stepper motor low side current sensing

By AntonEvmenenko, draft. Commit `850637fd88`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/README.md) | 877 | 0 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/targeted.md) | 619 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/phased.md) | 1837 | 0 | 0 |

876 of the 877 simulations of the examples give exactly the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [stepper_current_lowside](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/stepper_current_encoder.md) | 1 | `stepper_current_lowside/currents` | failed on dev |

## Files changed

- `src/common/base_classes/StepperDriver.h`
- `src/current_sense/LowsideCurrentSense.cpp`
- `src/drivers/StepperDriver2PWM.cpp`
- `src/drivers/StepperDriver4PWM.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 472 --phased`
