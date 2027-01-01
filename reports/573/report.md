# [#573](https://github.com/simplefoc/Arduino-FOC/pull/573) fix(current sense): swap the measured currents, not a variable with itself

By stijncarelsbergh. Commit `4707f2b454`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 0 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 0 | 32 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/low_side.md) | 773 | 0 | 0 |

1058 of the 3488 tests were not played: their program is the same as with dev, byte for byte, so their result is too.

841 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [edge_hub_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/edge_hub_hall.md) | 1 | `edge_hub_hall/cs_pins_swapped` | failed on dev |
| targeted | [Current sense, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_current_sense_3.md) | 16 | `current_sense_2/gimbal/AB_BA_++` | failed before: current of phase A, voltage on A |
| targeted | [Current sense, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_current_sense_3.md) | 16 | `current_sense_3/gimbal/BAC_+++` | failed before: current of phase A, voltage on A |

## Files changed

- `src/common/base_classes/CurrentSense.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 573 --phased`
