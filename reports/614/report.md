# [#614](https://github.com/simplefoc/Arduino-FOC/pull/614) Return false from ESP32 MCPWM current-sense ISR callbacks

By KY-google. Commit `9567d7268d`, tested on 2026-12-27.

- Merges into dev `ae7b3add93`: yes
- Compiles: not compiled in the simulator

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/current_sense/hardware_specific/esp32/esp32_mcpwm_mcu.cpp`
