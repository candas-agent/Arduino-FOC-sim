# [#400](https://github.com/simplefoc/Arduino-FOC/pull/400) [WIP] Esp32 I2S-based current sense (adc) driver

By mcells. Commit `ffcd9670d6`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes, except files the simulator does not compile (src/current_sense/hardware_specific/esp32/esp32_mcu.cpp)
- Compiles: **no**

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 252 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 570 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 1402 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/low_side.md) | 773 | 0 | 0 |
| [STM32 end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/stm32_end_to_end.md) | 111 | 29 | 0 |

1832 of the 3599 tests were not played: their program is the same as with dev, byte for byte, so their result is too.

## Does not compile

- `link error: undefined reference to _startADC3PinConversionInline()`

595 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | does not compile | 252 | `characterise_hub/values` | `link error: undefined reference to _startADC3PinConversionInline()` |
| targeted | does not compile | 570 | `current_sense_3/gimbal/ABC_+++` | compiles: link error: undefined reference to _startADC3PinConversionInline() |
| end-to-end | does not compile | 1402 | `phased/drone-encoder-3pwm_cs-dc_current-cascade-sine-perfect-none` |  |
| STM32 end-to-end | does not compile | 29 | `f103/drone-encoder-6pwm_sw_cs-dc_current-nocascade-svpwm-perfect-none` |  |

## What fails on dev and passes with this change

Nothing.

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | does not compile | 153 | `current_sense_3/gimbal/BAC_+++` | compiles: link error: undefined reference to _startADC3PinConversionInline() (dev: current of phase A, voltage on A) |
| end-to-end | does not compile | 2 | `phased/nema17-encoder-hybrid_cs_bc-dc_current-nocascade-svpwm-sense_errors-none` |  |
| STM32 end-to-end | does not compile | 1 | `f446/nema17_load-magnetic-hybrid_cs_bc-foc_current-cascade_ff-sine-perfect-none` |  |

## Files changed

- `src/current_sense/InlineCurrentSense.cpp`
- `src/current_sense/hardware_api.h`
- `src/current_sense/hardware_specific/esp32/esp32_i2s_driver.cpp`
- `src/current_sense/hardware_specific/esp32/esp32_i2s_driver.h`
- `src/current_sense/hardware_specific/esp32/esp32_mcu.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 400 --phased`
