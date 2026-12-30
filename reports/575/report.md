# [#575](https://github.com/simplefoc/Arduino-FOC/pull/575) fix(current sense): compare current magnitudes, not signed values

By stijncarelsbergh. Commit `1fbe78879f`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/targeted.md) | 862 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/phased.md) | 1837 | 2 | 1 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/low_side.md) | 773 | 1 | 0 |

789 of the 847 simulations of the examples compared give the same numbers as dev.

1 of the 1 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| end-to-end | [start-up, current (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_current.md) | 1 | `phased/nema17_load-magnetic-hybrid_cs_bc-voltage-cascade_ff-sine-sense_errors-none` | serial: sketch printed 'ERR-MOT:Align error!' |
| end-to-end | [start-up, current (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_current.md) | 1 | `phased/nema17-openloop-hybrid_cs_bc-estimated_current-cascade-sine-sense_errors-none` | serial: sketch printed 'ERR-MOT:Align error!' |
| low-side | [start-up, zero (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_sensor.md) | 1 | `phased/gimbal_load-encoder-3pwm_cs-voltage-nocascade-sine-cogging-none` | align setup zero zero_error 0.05892 (dev 0.005774) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/sensor_encoder.md) | 1 | `phased/drone-encoder-3pwm-estimated_current-nocascade-svpwm-cogging-none` | failed on dev |

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [Current sense, hybrid stepper, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_current_sense_hybrid_3.md) | 24 | `current_sense_hybrid_2/hybrid/AB_BC_++` | initFOC: returned 0 (dev: current of phase A, voltage on A) |
| targeted | [Current sense, hybrid stepper, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_current_sense_hybrid_3.md) | 24 | `current_sense_hybrid_3/hybrid/BAC_+++` | initFOC: returned 0 (dev: current of phase A, voltage on A, current of phase B, voltage on A) |
| end-to-end | [start-up, current (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_current.md) | 2 | `phased/nema17-encoder-hybrid_cs_bc-dc_current-nocascade-svpwm-sense_errors-none` | serial: sketch printed 'ERR-MOT:Align error!' |

## Files changed

- `src/common/base_classes/CurrentSense.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 575 --phased`
