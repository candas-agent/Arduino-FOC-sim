# [#529](https://github.com/simplefoc/Arduino-FOC/pull/529) Avoid reevaluating arguments in _round, _constrain, _sign.

By jaguilar. Commit `309c2940a6`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: **1 of 30 fail**: Test compiling (arduino:sam:arduino_due_x)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/README.md) | 877 | 148 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/targeted.md) | 619 | 126 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/phased.md) | 1837 | 774 | 0 |

716 of the 877 simulations of the examples give exactly the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [velocity_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/velocity_encoder.md) | 52 | `velocity_encoder/alignment` | setup_timeout (peak 30) +5 more |
| examples | [startup_hub_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/startup_gimbal_encoder.md) | 19 | `startup_hub_encoder/alignment` | setup_timeout (peak 30) +6 more |
| examples | [startup_drone_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/startup_gimbal_encoder.md) | 18 | `startup_drone_encoder/alignment` | setup_timeout (peak 30) +6 more |
| examples | [startup_gimbal_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/startup_gimbal_encoder.md) | 18 | `startup_gimbal_encoder/alignment` | setup_timeout (peak 30) +6 more |
| examples | [angle_openloop](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/angle_openloop.md) | 13 | `angle_openloop/gimbal/half` | p1 T3.1416 angle delta_error -3.142 (limit 0.15) +3 more |
| examples | [stepper_velocity_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/stepper_velocity_encoder.md) | 11 | `stepper_velocity_encoder/nema17_load/ramp_10` | setup_timeout (peak 30) +5 more |
| examples | [stepper_openloop_position](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/stepper_openloop.md) | 8 | `stepper_openloop_position/nema17/step` | p1 T6.2832 angle delta_error -6.283 (limit 0.15) +3 more |
| examples | [encoder_16384](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/encoder_500.md) | 3 | `encoder_16384/gimbal_load/fast` | setup_timeout (peak 30) +5 more |
| examples | [encoder_2048](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/encoder_500.md) | 3 | `encoder_2048/gimbal_load/fast` | setup_timeout (peak 30) +5 more |
| examples | [encoder_500](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/encoder_500.md) | 3 | `encoder_500/alignment` | setup_timeout (peak 30) +5 more |
| targeted | [Current sense, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/targeted_current_sense_3.md) | 44 | `current_sense_2/gimbal/AB_AC_+-` | current of phase C, voltage on A: read 0.187 A, true -0.187 A (tolerance 0.011) |
| targeted | [Current sense, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/targeted_current_sense_3.md) | 40 | `current_sense_3/gimbal/ABC_++-` | current of phase C, voltage on A: read 0.187 A, true -0.187 A (tolerance 0.011) |
| targeted | [Encoder index search](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/targeted_encoder_index.md) | 16 | `encoder_index/gimbal/enc_index0.2_reversed0` | monitor setup_timeout: setup() did not return within setup_max seconds: first at 12.000 s, peak 12 |
| targeted | [Current sense, hybrid stepper, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/targeted_current_sense_hybrid_3.md) | 12 | `current_sense_hybrid_2/hybrid/AB_AC_+-` | current of phase C, voltage on A: read 1.429 A, true -1.429 A (tolerance 0.031) |
| targeted | [Current sense, hybrid stepper, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/targeted_current_sense_hybrid_3.md) | 12 | `current_sense_hybrid_3/hybrid/ABC_++-` | current of phase C, voltage on A: read 1.428 A, true -1.429 A (tolerance 0.031) |
| targeted | [Extreme values and accuracy](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/targeted_extremes.md) | 1 | `extremes/basic` | _sign [usual]: 2 of 2 values wrong, first: 1: 0, 1 expected |
| targeted | does not compile | 1 | `integer_macros/integers` | compiles: src/common/base_classes/../foc_utils.h:8:28: error: non-floating-point argument in call to function ‘__builtin_signbit’ |
| end-to-end | [start-up, index (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/step_sensor.md) | 545 | `phased/drone-encoder-3pwm-estimated_current-cascade-sine-perfect-none` | fails in: start-up, index |
| end-to-end | [angle (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/step_angle.md) | 229 | `phased/drone-openloop-3pwm-estimated_current-cascade-sine-perfect-none` | fails in: angle |

## What fails on dev and passes with this change

Nothing.

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [Current sense, hybrid stepper, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/targeted_current_sense_hybrid_3.md) | 12 | `current_sense_hybrid_2/hybrid/AB_BC_+-` | current of phase A, voltage on A: read -0.000 A, true 1.429 A (tolerance 0.031) (dev: current of phase A, voltage on A) |
| targeted | [Current sense, hybrid stepper, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/targeted_current_sense_hybrid_3.md) | 12 | `current_sense_hybrid_3/hybrid/BAC_++-` | current of phase A, voltage on A: read 0.000 A, true 1.429 A (tolerance 0.031) (dev: current of phase A, voltage on A, current of phase B, voltage on A) |
| targeted | [Current sense, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/targeted_current_sense_3.md) | 8 | `current_sense_3/gimbal/BAC_++-` | current of phase A, voltage on A: read -0.381 A, true 0.381 A (tolerance 0.011) (dev: current of phase A, voltage on A) |
| targeted | [Current sense, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/targeted_current_sense_3.md) | 4 | `current_sense_2/gimbal/AB_CA_--` | current of phase A, voltage on A: read -0.381 A, true 0.381 A (tolerance 0.011) (dev: current of phase A, voltage on A) |
| end-to-end | [start-up, index (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/step_sensor.md) | 2 | `phased/nema17-encoder-hybrid_cs_bc-dc_current-nocascade-svpwm-sense_errors-none` | fails in: start-up, index |

## Files changed

- `src/common/foc_utils.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 529 --phased`
