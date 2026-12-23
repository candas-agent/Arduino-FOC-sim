# [#546](https://github.com/simplefoc/Arduino-FOC/pull/546) stm32: do not declare ADC interrupts unless using SIMPLEFOC_STM32_ADC_INTERRUPT

By Moddingear. Commit `cb1f4fb4de`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: not compiled in the simulator; boards: pass

Not played: the simulator does not compile the files it changes.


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
