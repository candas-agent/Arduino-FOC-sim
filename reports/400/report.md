# [#400](https://github.com/simplefoc/Arduino-FOC/pull/400) [WIP] Esp32 I2S-based current sense (adc) driver

By mcells. Commit `ffcd9670d6`, tested on 2026-12-26.

- Merges into dev `ae7b3add93`: yes, except files the simulator does not compile (src/current_sense/hardware_specific/esp32/esp32_mcu.cpp)
- Compiles: **no**

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/README.md) | 877 | 251 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/targeted.md) | 673 | 522 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/phased.md) | 1837 | 1402 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/low_side.md) | 773 | 0 | 0 |

## Does not compile

- `link error: undefined reference to _startADC3PinConversionInline()`

595 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | does not compile | 251 | `characterise_hub/values` | `link error: undefined reference to _startADC3PinConversionInline()` |
| targeted | does not compile | 522 | `current_sense_3/gimbal/ABC_+++` | compiles: link error: undefined reference to _startADC3PinConversionInline() |
| end-to-end | does not compile | 1402 | `phased/drone-encoder-3pwm_cs-dc_current-cascade-sine-perfect-none` |  |

## What fails on dev and passes with this change

Nothing.

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | does not compile | 91 | `current_sense_3/gimbal/BAC_+++` | compiles: link error: undefined reference to _startADC3PinConversionInline() (dev: current of phase A, voltage on A) |
| end-to-end | does not compile | 2 | `phased/nema17-encoder-hybrid_cs_bc-dc_current-nocascade-svpwm-sense_errors-none` |  |

## Files changed

- `src/current_sense/InlineCurrentSense.cpp`
- `src/current_sense/hardware_api.h`
- `src/current_sense/hardware_specific/esp32/esp32_i2s_driver.cpp`
- `src/current_sense/hardware_specific/esp32/esp32_i2s_driver.h`
- `src/current_sense/hardware_specific/esp32/esp32_mcu.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 400 --phased`
