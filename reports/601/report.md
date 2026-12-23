# [#601](https://github.com/simplefoc/Arduino-FOC/pull/601) Preliminary port to HALv2

By Moddingear. Commit `34484b7234`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/targeted.md) | 2 | 0 | 0 |

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

Nothing.

## Files changed

- `src/current_sense/hardware_specific/stm32/stm32_adc_hal.h`
- `src/current_sense/hardware_specific/stm32/stm32_adc_utils.cpp`
- `src/current_sense/hardware_specific/stm32/stm32_adc_utils.h`
- `src/current_sense/hardware_specific/stm32/stm32_handle_types.h`
- `src/current_sense/hardware_specific/stm32/stm32_mcu.cpp`
- `src/current_sense/hardware_specific/stm32/stm32_mcu.h`
- `src/drivers/hardware_specific/stm32/stm32_handle_types.h`
- `src/drivers/hardware_specific/stm32/stm32_mcu.cpp`
- `src/drivers/hardware_specific/stm32/stm32_mcu.h`
- `src/drivers/hardware_specific/stm32/stm32_searchtimers.cpp`
- `src/drivers/hardware_specific/stm32/stm32_searchtimers.h`
- `src/drivers/hardware_specific/stm32/stm32_timerutils.cpp`
- `src/drivers/hardware_specific/stm32/stm32_timerutils.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 601`
