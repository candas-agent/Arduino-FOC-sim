# [#602](https://github.com/simplefoc/Arduino-FOC/pull/602) stm32 findtimer: allow inverted channel usage

By Moddingear. Commit `d1258c6121`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 418 | 1 | 0 |
| [STM32 end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/stm32_end_to_end.md) | 111 | 3 | 0 |

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [6PWM on STM32 timers](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_six_pwm.md) | 1 | `stm32_six_pwm/timer_choice` | F103, pairs on TIM1 and TIM8: expected: hardware 6PWM; got: crash in the driver init (invalid memory access) |
| STM32 end-to-end | [start-up, init (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_sensor.md) | 2 | `f103/drone-encoder-6pwm_sw_cs-dc_current-nocascade-svpwm-perfect-none` | run: the simulator stopped without a result (exit code -11): the sketch or the library crashed, see /home/runner/work/Arduino-FOC-sim/Arduino-FOC-sim/out/phased/lib/runs/f103__drone-encoder-6pwm_sw_cs |
| STM32 end-to-end | [start-up, init (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_sensor.md) | 1 | `f103/gimbal-hall-6pwm_sw_cs-foc_current-cascade-sine-perfect-none` | run: the simulator stopped without a result (exit code -11): the sketch or the library crashed, see /home/runner/work/Arduino-FOC-sim/Arduino-FOC-sim/out/phased/lib/runs/f103__gimbal-hall-6pwm_sw_cs-f |

## What fails on dev and passes with this change

Nothing.

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [Low-side current sense on STM32, 6PWM without a timer for the ADC](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_current_sense_six_pwm.md) | 2 | `stm32_current_sense_six_pwm/f103_six_pwm_no_timer` | run: ended early, exit code -11 (dev: 6PWM, no timer for the ADC: starts [F103]) |
| targeted | [6PWM on STM32 timers](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_six_pwm.md) | 1 | `stm32_six_pwm/timer_outputs` | hardware, F103, TIM1 pairs: all off after init: high/low sides on: A 0.000/1.000, B 0.000/1.000, C 0.000/1.000 of the period (dev: hardware, F103, TIM1 pairs: all off after init, hardware, F103, TIM8 |

## Files changed

- `src/drivers/hardware_specific/stm32/stm32_searchtimers.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 602`
