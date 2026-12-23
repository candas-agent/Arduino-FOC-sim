# [#585](https://github.com/simplefoc/Arduino-FOC/pull/585) stm32: fix ADC build for STM32G0

By wentx333. Commit `6108f509dd`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: not compiled in the simulator; boards: pass

Not played: the simulator does not compile the files it changes.


## Files changed

- `.github/workflows/stm32.yml`
- `src/current_sense/hardware_specific/stm32/stm32_adc_utils.cpp`
