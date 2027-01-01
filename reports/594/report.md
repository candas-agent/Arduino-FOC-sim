# [#594](https://github.com/simplefoc/Arduino-FOC/pull/594) STM32F1: re-enable the injected ADC interrupt after each conversion

By Candas1. Commit `3fe8bfef41`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 418 | 0 | 18 |
| [STM32 end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/stm32_end_to_end.md) | 98 | 0 | 0 |

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Two motors on one STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_two_motors.md) | 12 | `stm32_two_motors/f103_TIM1_TIM4` | a part of it: TIM1 and TIM4: currents, motor 2 [F103], TIM1 and TIM4: age, motor 2 [F103], TIM1 and TIM4: closed loop, motor 2 [F103] |
| targeted | [Low-side current sense on STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_current_sense.md) | 6 | `stm32_current_sense/f103_TIM2` | a part of it: TIM2: currents [F103], TIM2: age [F103], TIM2: currents, other pins read [F103] |

## Files changed

- `src/current_sense/hardware_specific/stm32/stm32f1/stm32f1_mcu.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 594`
