# [#554](https://github.com/simplefoc/Arduino-FOC/pull/554) stm32_adc_utils: make constexpr some functions, add _OPAMP_internal_channel_to_ADC

By Moddingear. Commit `9676c80f12`, tested on 2026-12-24.

- Merges into dev `ae7b3add93`: yes
- Compiles: not compiled in the simulator; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/current_sense/hardware_specific/stm32/stm32_adc_utils.cpp`
- `src/current_sense/hardware_specific/stm32/stm32_adc_utils.h`
