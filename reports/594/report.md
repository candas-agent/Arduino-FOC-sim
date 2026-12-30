# [#594](https://github.com/simplefoc/Arduino-FOC/pull/594) STM32F1: re-enable the injected ADC interrupt after each conversion

By Candas1. Commit `3fe8bfef41`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/targeted.md) | 404 | 1 | 17 |

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [Two motors on one STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_two_motors.md) | 1 | `stm32_two_motors/f103_TIM4_TIM1` | TIM4 and TIM1: age, motor 2 [F103]: a new current is read 50 us later at most, PWM period 40 us |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Two motors on one STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_two_motors.md) | 11 | `stm32_two_motors/f103_TIM1_TIM4` | a part of it: TIM1 and TIM4: currents, motor 2 [F103], TIM1 and TIM4: age, motor 2 [F103], TIM1 and TIM4: closed loop, motor 2 [F103] |
| targeted | [Low-side current sense on STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_current_sense.md) | 6 | `stm32_current_sense/f103_TIM2` | a part of it: TIM2: currents [F103], TIM2: age [F103], TIM2: currents, other pins read [F103] |

## Files changed

- `src/current_sense/hardware_specific/stm32/stm32f1/stm32f1_mcu.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 594`
