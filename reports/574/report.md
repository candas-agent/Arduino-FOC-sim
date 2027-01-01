# [#574](https://github.com/simplefoc/Arduino-FOC/pull/574) fix(current sense): check the polarity of the channel that was just relabelled

By stijncarelsbergh. Commit `6ad99f156b`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 0 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 0 | 2 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/low_side.md) | 773 | 0 | 0 |

1058 of the 3488 tests were not played: their program is the same as with dev, byte for byte, so their result is too.

841 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [stepper_current_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/stepper_current_encoder.md) | 1 | `stepper_current_encoder/cs_swapped_coil_a_inverted` | failed on dev |
| targeted | [Current sense, stepper](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_current_sense_stepper.md) | 2 | `current_sense_stepper/stepper/BA_++` | failed before: current of phase A, voltage on A |

## Files changed

- `src/common/base_classes/CurrentSense.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 574 --phased`
