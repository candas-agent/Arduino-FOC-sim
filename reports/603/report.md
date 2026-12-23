# [#603](https://github.com/simplefoc/Arduino-FOC/pull/603) ESP32: support ESP-IDF 6 (arduino-esp32 4.x) in the MCPWM and LEDC drivers

By Scale-Flow. Commit `7c38398d40`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: not compiled in the simulator

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/current_sense/hardware_specific/esp32/esp32_mcpwm_mcu.cpp`
- `src/drivers/hardware_specific/esp32/esp32_driver_mcpwm.cpp`
- `src/drivers/hardware_specific/esp32/esp32_driver_mcpwm.h`
- `src/drivers/hardware_specific/esp32/esp32_ledc_mcu.cpp`
- `src/drivers/hardware_specific/esp32/mcpwm_private.h`
