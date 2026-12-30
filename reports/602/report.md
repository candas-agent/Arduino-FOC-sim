# [#602](https://github.com/simplefoc/Arduino-FOC/pull/602) stm32 findtimer: allow inverted channel usage

By Moddingear. Commit `d1258c6121`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/targeted.md) | 404 | 1 | 0 |

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [6PWM on STM32 timers](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_six_pwm.md) | 1 | `stm32_six_pwm/timer_choice` | F103, pairs on TIM1 and TIM8: expected: hardware 6PWM; got: crash in the driver init (invalid memory access) |

## What fails on dev and passes with this change

Nothing.

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [6PWM on STM32 timers](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_stm32_six_pwm.md) | 1 | `stm32_six_pwm/timer_outputs` | hardware, F103, TIM1 pairs: all off after init: high/low sides on: A 0.000/1.000, B 0.000/1.000, C 0.000/1.000 of the period (dev: hardware, F103, TIM1 pairs: all off after init, hardware, F103, TIM8 |

## Files changed

- `src/drivers/hardware_specific/stm32/stm32_searchtimers.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 602`
