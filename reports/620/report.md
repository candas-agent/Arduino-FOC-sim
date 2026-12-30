# [#620](https://github.com/simplefoc/Arduino-FOC/pull/620) Fix ESP32 inline ADC on Arduino-ESP32 3.x, reject unsafe ISR low-side path, and fix params leak

By AdoHaha. Commit `a308ded63f`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: not compiled in the simulator

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/current_sense/hardware_specific/esp32/esp32_adc_driver.cpp`
- `src/current_sense/hardware_specific/esp32/esp32_mcpwm_mcu.cpp`
- `src/current_sense/hardware_specific/esp32/esp32_mcu.cpp`
