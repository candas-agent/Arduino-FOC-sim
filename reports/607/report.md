# [#607](https://github.com/simplefoc/Arduino-FOC/pull/607) ESP32: don't request a context switch from the MCPWM current sense callbacks

By eps82-pitt. Commit `5dd0483100`, tested on 2026-12-24.

- Merges into dev `ae7b3add93`: yes
- Compiles: not compiled in the simulator

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/current_sense/hardware_specific/esp32/esp32_mcpwm_mcu.cpp`
