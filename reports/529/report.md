# [#529](https://github.com/simplefoc/Arduino-FOC/pull/529) Avoid reevaluating arguments in _round, _constrain, _sign.

By jaguilar. Commit `309c2940a6`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/README.md) | 878 | 159 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/targeted.md) | 862 | 137 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/phased.md) | 1837 | 774 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/low_side.md) | 773 | 230 | 0 |

666 of the 847 simulations of the examples compared give the same numbers as dev.

0 of the 230 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [velocity_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/velocity_encoder.md) | 52 | `velocity_encoder/alignment` | setup_timeout (peak 30) +5 more |
| examples | [startup_hub_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/startup_gimbal_encoder.md) | 19 | `startup_hub_encoder/alignment` | setup_timeout (peak 30) +6 more |
| examples | [startup_drone_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/startup_gimbal_encoder.md) | 18 | `startup_drone_encoder/alignment` | setup_timeout (peak 30) +6 more |
| examples | [startup_gimbal_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/startup_gimbal_encoder.md) | 18 | `startup_gimbal_encoder/alignment` | setup_timeout (peak 30) +6 more |
| examples | [stepper_openloop_position](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/stepper_openloop.md) | 16 | `stepper_openloop_position/nema17/small` | p1 T0.1 angle delta_error -0.1 (limit 0.05) +3 more |
| examples | [angle_openloop](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/angle_openloop.md) | 14 | `angle_openloop/gimbal/half` | p1 T3.1416 angle delta_error -3.142 (limit 0.15) +3 more |
| examples | [stepper_velocity_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/stepper_velocity_encoder.md) | 12 | `stepper_velocity_encoder/nema17_load/ramp_10` | setup_timeout (peak 30) +5 more |
| examples | [encoder_500](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/encoder_500.md) | 4 | `encoder_500/alignment` | setup_timeout (peak 30) +5 more |
| examples | [encoder_16384](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/encoder_500.md) | 3 | `encoder_16384/gimbal_load/fast` | setup_timeout (peak 30) +5 more |
| examples | [encoder_2048](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/encoder_500.md) | 3 | `encoder_2048/gimbal_load/fast` | setup_timeout (peak 30) +5 more |
| targeted | [Current sense, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_current_sense_3.md) | 44 | `current_sense_2/gimbal/AB_AC_+-` | current of phase C, voltage on A: read 0.187 A, true -0.187 A (tolerance 0.011) |
| targeted | [Current sense, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_current_sense_3.md) | 40 | `current_sense_3/gimbal/ABC_++-` | current of phase C, voltage on A: read 0.187 A, true -0.187 A (tolerance 0.011) |
| targeted | [Encoder index search](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_encoder_index.md) | 16 | `encoder_index/gimbal/enc_index0.2_reversed0` | monitor setup_timeout: setup() did not return within setup_max seconds: first at 12.000 s, peak 12 |
| targeted | [Current sense, hybrid stepper, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_current_sense_hybrid_3.md) | 12 | `current_sense_hybrid_2/hybrid/AB_AC_+-` | current of phase C, voltage on A: read 1.429 A, true -1.429 A (tolerance 0.031) |
| targeted | [Current sense, hybrid stepper, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_current_sense_hybrid_3.md) | 12 | `current_sense_hybrid_3/hybrid/ABC_++-` | current of phase C, voltage on A: read 1.428 A, true -1.429 A (tolerance 0.031) |
| targeted | [Current sense, low side](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_current_sense_low_side.md) | 10 | `current_sense_low_side/gimbal/ABC_-+-` | current of phase C, voltage on A: read 0.195 A, true -0.195 A (tolerance 0.011) |
| targeted | [Extreme values and accuracy](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_extremes.md) | 1 | `extremes/basic` | _sign [usual]: 2 of 2 values wrong, first: 1: 0, 1 expected |
| targeted | [Feed-forward, open loop, stop and limits](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_torque_loop.md) | 1 | `torque_loop/open_loop` | angle_openloop: angle [usual]: 0.000 rad in 0.2 s at 10 rad/s, 2.000 expected |
| targeted | does not compile | 1 | `integer_macros/integers` | compiles: src/common/base_classes/../foc_utils.h:8:28: error: non-floating-point argument in call to function ‘__builtin_signbit’ |
| end-to-end | [start-up, index (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_sensor.md) | 544 | `phased/drone-encoder-3pwm-estimated_current-cascade-sine-perfect-none` | setup_timeout (peak 30) +2 more |
| end-to-end | [angle (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_angle.md) | 229 | `phased/drone-openloop-3pwm-estimated_current-cascade-sine-perfect-none` | p4 P4 move 3 angle delta_error -2.997 (limit 0.15) +4 more |
| end-to-end | [tune (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_tune.md) | 1 | `phased/drone-encoder-3pwm-estimated_current-nocascade-svpwm-cogging-none` | 1 tune gains: gains not printed |
| low-side | [start-up, index (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_sensor.md) | 157 | `phased/drone-encoder-3pwm_cs-dc_current-cascade-sine-perfect-none` | setup_timeout (peak 30) +2 more |
| low-side | [angle (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_angle.md) | 73 | `phased/drone-openloop-3pwm_cs-dc_current-cascade-sine-perfect-none` | p4 P4 move 3 angle delta_error -2.998 (limit 0.15) +4 more |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Extreme values and accuracy](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_extremes.md) | 1 | `extremes/bad_input` | a part of it: PID: one bad input [NaN], PID with a ramp: one bad input [NaN] |

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [Current sense, hybrid stepper, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_current_sense_hybrid_3.md) | 12 | `current_sense_hybrid_2/hybrid/AB_BC_+-` | current of phase A, voltage on A: read -0.000 A, true 1.429 A (tolerance 0.031) (dev: current of phase A, voltage on A) |
| targeted | [Current sense, hybrid stepper, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_current_sense_hybrid_3.md) | 12 | `current_sense_hybrid_3/hybrid/BAC_++-` | current of phase A, voltage on A: read 0.000 A, true 1.429 A (tolerance 0.031) (dev: current of phase A, voltage on A, current of phase B, voltage on A) |
| targeted | [Current sense, 3 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_current_sense_3.md) | 8 | `current_sense_3/gimbal/BAC_++-` | current of phase A, voltage on A: read -0.381 A, true 0.381 A (tolerance 0.011) (dev: current of phase A, voltage on A) |
| targeted | [Calibration again (MFR)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_calibrate_again.md) | 4 | `calibrate_again/gimbal/encoder_index_ABC` | run: stopped after 20 s of computing (endless loop?) (dev: stands still, second) |
| targeted | [Current sense, 2 sensors](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_current_sense_3.md) | 4 | `current_sense_2/gimbal/AB_CA_--` | current of phase A, voltage on A: read -0.381 A, true 0.381 A (tolerance 0.011) (dev: current of phase A, voltage on A) |
| end-to-end | [start-up, index (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_sensor.md) | 2 | `phased/nema17-encoder-hybrid_cs_bc-dc_current-nocascade-svpwm-sense_errors-none` | setup_timeout (peak 30) +2 more |

## Files changed

- `src/common/foc_utils.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 529 --phased`
