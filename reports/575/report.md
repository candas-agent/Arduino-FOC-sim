# [#575](https://github.com/simplefoc/Arduino-FOC/pull/575) fix(current sense): compare current magnitudes, not signed values

By stijncarelsbergh. Commit `1fbe78879f`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/targeted.md) | 619 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/phased.md) | 1837 | 2 | 0 |

877 of the 877 simulations of the examples give exactly the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| end-to-end | [start-up, current (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_current.md) | 1 | `phased/nema17_load-magnetic-hybrid_cs_bc-voltage-cascade_ff-sine-sense_errors-none` | fails in: start-up, current |
| end-to-end | [start-up, current (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_current.md) | 1 | `phased/nema17-openloop-hybrid_cs_bc-estimated_current-cascade-sine-sense_errors-none` | fails in: start-up, current |

## What fails on dev and passes with this change

Nothing.

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [Current sense, hybrid stepper, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/targeted_current_sense_hybrid_3.md) | 24 | `current_sense_hybrid_2/hybrid/AB_BC_++` | initFOC: returned 0 (dev: current of phase A, voltage on A) |
| targeted | [Current sense, hybrid stepper, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/targeted_current_sense_hybrid_3.md) | 24 | `current_sense_hybrid_3/hybrid/BAC_+++` | initFOC: returned 0 (dev: current of phase A, voltage on A, current of phase B, voltage on A) |
| end-to-end | [start-up, current (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_current.md) | 2 | `phased/nema17-encoder-hybrid_cs_bc-dc_current-nocascade-svpwm-sense_errors-none` | fails in: start-up, current |

## Files changed

- `src/common/base_classes/CurrentSense.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 575 --phased`
