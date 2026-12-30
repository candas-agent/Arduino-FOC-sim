# [#601](https://github.com/simplefoc/Arduino-FOC/pull/601) Preliminary port to HALv2

By Moddingear. Commit `34484b7234`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/targeted.md) | 89 | 70 | 0 |

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [Low-side current sense on STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_stm32_current_sense.md) | 70 | `stm32_current_sense/f103_TIM1` | TIM1: starts [F103]: current_sense.init() failed |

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
