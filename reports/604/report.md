# [#604](https://github.com/simplefoc/Arduino-FOC/pull/604) LowsideCurrentSense: wait for the first ADC conversion before calibrating the offsets

By Candas1. Commit `ddd124ac1c`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 0 | 162 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/low_side.md) | 773 | 0 | 0 |
| [STM32 end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/stm32_end_to_end.md) | 111 | 1 | 1 |

2714 of the 3599 tests were not played: their program is the same as with dev, byte for byte, so their result is too.

847 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| STM32 end-to-end | [tune (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 1 | `esc1/drone-encoder-6pwm_cs_abc-foc_current-nocascade-svpwm-cs_a_inverted-none` | p0 P1 iq step iq settling_time 0.0012 (dev 0.0006) +1 more |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Two motors on one STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_two_motors.md) | 95 | `stm32_two_motors/f103_TIM1_TIM8` | a part of it: TIM1 and TIM8: zero, motor 1 [F103] |
| targeted | [Low-side current sense on STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_current_sense.md) | 65 | `stm32_current_sense/f103_TIM1` | low-side current sense on STM32: the calibration of the zero reads the ADC before its first conversion. This first reading is 0 V, and the mean of the 2000 readings is off by one step of the ADC (simplefoc/Arduino-FOC#604) |
| targeted | [Low-side current sense on the B-G431B-ESC1](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_current_sense_esc1.md) | 2 | `stm32_current_sense_esc1/esc1_TIM1` | low-side current sense on STM32: the calibration of the zero reads the ADC before its first conversion. This first reading is 0 V, and the mean of the 2000 readings is off by one step of the ADC (simplefoc/Arduino-FOC#604) |
| STM32 end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_encoder.md) | 1 | `f103/drone-encoder-3pwm_cs-dc_current-nocascade-svpwm-cogging-loop_pause` | failed on dev |

## Files changed

- `src/current_sense/LowsideCurrentSense.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 604 --phased`
