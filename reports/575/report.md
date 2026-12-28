# [#575](https://github.com/simplefoc/Arduino-FOC/pull/575) fix(current sense): compare current magnitudes, not signed values

By stijncarelsbergh. Commit `1fbe78879f`, tested on 2026-12-28.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/README.md) | 878 | 0 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/targeted.md) | 675 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/phased.md) | 1837 | 2 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/low_side.md) | 773 | 0 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| end-to-end | [start-up, current (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/step_current.md) | 1 | `phased/nema17_load-magnetic-hybrid_cs_bc-voltage-cascade_ff-sine-sense_errors-none` | serial: sketch printed 'ERR-MOT:Align error!' |
| end-to-end | [start-up, current (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/step_current.md) | 1 | `phased/nema17-openloop-hybrid_cs_bc-estimated_current-cascade-sine-sense_errors-none` | serial: sketch printed 'ERR-MOT:Align error!' |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_hall.md) | 1 | `angle_hall/gimbal_load/half@dead_time` | failed on dev |

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [Current sense, hybrid stepper, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/targeted_current_sense_hybrid_3.md) | 24 | `current_sense_hybrid_2/hybrid/AB_BC_++` | initFOC: returned 0 (dev: current of phase A, voltage on A) |
| targeted | [Current sense, hybrid stepper, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/targeted_current_sense_hybrid_3.md) | 24 | `current_sense_hybrid_3/hybrid/BAC_+++` | initFOC: returned 0 (dev: current of phase A, voltage on A, current of phase B, voltage on A) |
| end-to-end | [start-up, current (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/step_current.md) | 2 | `phased/nema17-encoder-hybrid_cs_bc-dc_current-nocascade-svpwm-sense_errors-none` | serial: sketch printed 'ERR-MOT:Align error!' |

## Files changed

- `src/common/base_classes/CurrentSense.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 575 --phased`
