# [#105](https://github.com/simplefoc/Arduino-FOC-drivers/pull/105) Fix stm32 brake error handler triggering caused by Arduino

By Moddingear. Commit `08b86e4ba3`, tested on 2026-12-30.

- Merges into dev `1f67e02e68`: yes
- Compiles: not compiled in the simulator; boards: 2 fail, but not only here: Test compile (STMicroelectronics:stm32:GenF1:pnum=BLUEPILL_F103C8, - name: STMicroelectronics:stm..., Test compile (STMicroelectronics:stm32:Nucleo_64:pnum=NUCLEO_F411RE, - name: STMicroelectronics:s...
- Played with the main library, dev `ae7b3add93`; only the tests that use what it changes

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/brake/stm32/stm32_brake.cpp`
