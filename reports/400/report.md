# [#400](https://github.com/simplefoc/Arduino-FOC/pull/400) [WIP] Esp32 I2S-based current sense (adc) driver

By mcells. Commit `ffcd9670d6`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes, except files the simulator does not compile (src/current_sense/hardware_specific/esp32/esp32_mcu.cpp)
- Compiles: **no**

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/README.md) | 878 | 252 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/targeted.md) | 862 | 563 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/phased.md) | 1837 | 1402 | 1 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/low_side.md) | 773 | 1 | 0 |

## Does not compile

- `link error: undefined reference to _startADC3PinConversionInline()`

544 of the 847 simulations of the examples compared give the same numbers as dev.

0 of the 1 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | does not compile | 252 | `characterise_hub/values` | `link error: undefined reference to _startADC3PinConversionInline()` |
| targeted | does not compile | 563 | `current_sense_3/gimbal/ABC_+++` | compiles: link error: undefined reference to _startADC3PinConversionInline() |
| end-to-end | does not compile | 1402 | `phased/drone-encoder-3pwm_cs-dc_current-cascade-sine-perfect-none` |  |
| low-side | [start-up, zero (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_sensor.md) | 1 | `phased/gimbal_load-encoder-3pwm_cs-voltage-nocascade-sine-cogging-none` | align setup zero zero_error 0.05892 (dev 0.005774) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/sensor_encoder.md) | 1 | `phased/drone-encoder-3pwm-estimated_current-nocascade-svpwm-cogging-none` | failed on dev |

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | does not compile | 119 | `current_sense_3/gimbal/BAC_+++` | compiles: link error: undefined reference to _startADC3PinConversionInline() (dev: current of phase A, voltage on A) |
| end-to-end | does not compile | 2 | `phased/nema17-encoder-hybrid_cs_bc-dc_current-nocascade-svpwm-sense_errors-none` |  |

## Files changed

- `src/current_sense/InlineCurrentSense.cpp`
- `src/current_sense/hardware_api.h`
- `src/current_sense/hardware_specific/esp32/esp32_i2s_driver.cpp`
- `src/current_sense/hardware_specific/esp32/esp32_i2s_driver.h`
- `src/current_sense/hardware_specific/esp32/esp32_mcu.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 400 --phased`
