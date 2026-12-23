# [#594](https://github.com/simplefoc/Arduino-FOC/pull/594) STM32F1: re-enable the injected ADC interrupt after each conversion

By Candas1. Commit `3fe8bfef41`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: not compiled in the simulator; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/current_sense/hardware_specific/stm32/stm32f1/stm32f1_mcu.cpp`
