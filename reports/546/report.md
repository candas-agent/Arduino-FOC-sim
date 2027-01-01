# [#546](https://github.com/simplefoc/Arduino-FOC/pull/546) stm32: do not declare ADC interrupts unless using SIMPLEFOC_STM32_ADC_INTERRUPT

By Moddingear. Commit `cb1f4fb4de`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: pass

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 418 | 0 | 0 |
| [STM32 end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/stm32_end_to_end.md) | 478 | 0 | 0 |

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

Nothing.

## Files changed

- `src/current_sense/hardware_specific/stm32/stm32f1/stm32f1_hal.cpp`
- `src/current_sense/hardware_specific/stm32/stm32f1/stm32f1_mcu.cpp`
- `src/current_sense/hardware_specific/stm32/stm32f4/stm32f4_hal.cpp`
- `src/current_sense/hardware_specific/stm32/stm32f4/stm32f4_mcu.cpp`
- `src/current_sense/hardware_specific/stm32/stm32g4/stm32g4_hal.cpp`
- `src/current_sense/hardware_specific/stm32/stm32g4/stm32g4_mcu.cpp`
- `src/current_sense/hardware_specific/stm32/stm32h7/stm32h7_hal.cpp`
- `src/current_sense/hardware_specific/stm32/stm32h7/stm32h7_mcu.cpp`
- `src/current_sense/hardware_specific/stm32/stm32l4/stm32l4_hal.cpp`
- `src/current_sense/hardware_specific/stm32/stm32l4/stm32l4_mcu.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 546`
