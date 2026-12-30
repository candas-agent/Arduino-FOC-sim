# [#604](https://github.com/simplefoc/Arduino-FOC/pull/604) LowsideCurrentSense: wait for the first ADC conversion before calibrating the offsets

By Candas1. Commit `ddd124ac1c`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/targeted.md) | 1177 | 5 | 157 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/low_side.md) | 773 | 0 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [Two motors on one STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_two_motors.md) | 3 | `stm32_two_motors/f446_TIM1_TIM4` | TIM1 and TIM4: closed loop, motor 2 [F446]: true current at most 2.124 A away from its target (-3 A) |
| targeted | [Low-side current sense on STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_current_sense.md) | 2 | `stm32_current_sense/g431_TIM2` | TIM2: currents [G431]: largest error 1241.2 steps of the ADC: phase B, 0.00 A read for -20.00 A |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Two motors on one STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_two_motors.md) | 92 | `stm32_two_motors/f103_TIM1_TIM8` | a part of it: TIM1 and TIM8: zero, motor 1 [F103] |
| targeted | [Low-side current sense on STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_current_sense.md) | 63 | `stm32_current_sense/f103_TIM1` | low-side current sense on STM32: the calibration of the zero reads the ADC before its first conversion. This first reading is 0 V, and the mean of the 2000 readings is off by one step of the ADC (simplefoc/Arduino-FOC#604) |
| targeted | [Low-side current sense on the B-G431B-ESC1](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_current_sense_esc1.md) | 2 | `stm32_current_sense_esc1/esc1_TIM1` | low-side current sense on STM32: the calibration of the zero reads the ADC before its first conversion. This first reading is 0 V, and the mean of the 2000 readings is off by one step of the ADC (simplefoc/Arduino-FOC#604) |

## Files changed

- `src/current_sense/LowsideCurrentSense.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 604 --phased`
