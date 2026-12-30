# [#102](https://github.com/simplefoc/Arduino-FOC-drivers/pull/102) Improve Phoque-series current sense code

By Moddingear. Commit `a390f34654`, tested on 2026-12-30.

- Merges into dev `1f67e02e68`: yes
- Compiles: not compiled in the simulator; boards: 2 fail, but not only here: Test compile (STMicroelectronics:stm32:GenF1:pnum=BLUEPILL_F103C8, - name: STMicroelectronics:stm..., Test compile (STMicroelectronics:stm32:Nucleo_64:pnum=NUCLEO_F411RE, - name: STMicroelectronics:s...
- Played with the main library, dev `ae7b3add93`; only the tests that use what it changes

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/current_sense/phoque/Phoque_CurrentSense.cpp`
- `src/current_sense/phoque/Phoque_CurrentSense.hpp`
- `src/current_sense/phoque1/Phoque1_CurrentSense.cpp`
- `src/current_sense/phoque1/Phoque1_CurrentSense.hpp`
- `src/current_sense/phoque2/Phoque2_CurrentSense.cpp`
- `src/current_sense/phoque2/Phoque2_CurrentSense.hpp`
- `src/current_sense/phoque2a/Phoque2a_CurrentSense.cpp`
