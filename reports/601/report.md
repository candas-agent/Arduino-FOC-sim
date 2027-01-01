# [#601](https://github.com/simplefoc/Arduino-FOC/pull/601) Preliminary port to HALv2

By Moddingear. Commit `34484b7234`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 418 | 190 | 2 |
| [STM32 end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/stm32_end_to_end.md) | 111 | 54 | 0 |

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [Two motors on one STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_two_motors.md) | 96 | `stm32_two_motors/f103_TIM1_TIM8` | TIM1 and TIM8: starts, motor 1 [F103]: current_sense.init() failed |
| targeted | [Low-side current sense on STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_current_sense.md) | 70 | `stm32_current_sense/f103_TIM1` | TIM1: starts [F103]: current_sense.init() failed |
| targeted | [In-line current sense and analogRead() on STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_analog_read.md) | 18 | `stm32_analog_read/f103_low_side_and_pin` | starts [F103]: low-side current sense of motor 1: driver.init() right, current_sense.init() failed |
| targeted | [Position sensors with interrupts on STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_sensors.md) | 6 | `stm32_sensors/f103_irq_encoder_and_low_side` | starts [F103]: driver.init() right, current_sense.init() failed |
| STM32 end-to-end | [tune (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 14 | `f103/drone-encoder-3pwm_cs-dc_current-nocascade-svpwm-bemf_harmonics-none` | p0 P1 iq step iq: never settled within 0.278 of 1 |
| STM32 end-to-end | [tune (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 9 | `f103/hub-hall-3pwm_cs-foc_current-cascade-sine-cs_a_inverted-none` | p0 P1 iq step iq mean 0 (dev 0.9862) +1 more |
| STM32 end-to-end | [tune (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 7 | `f103/hub-hall_smooth-6pwm_cs-foc_current-nocascade-svpwm-perfect-none` | p0 P1 iq step iq mean 0 (dev 1.018) +1 more |
| STM32 end-to-end | [tune (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 7 | `f446/drone-magnetic-3pwm_cs-foc_current-nocascade-svpwm-perfect-none` | p0 P1 iq step iq: never settled within 0.278 of 1 |
| STM32 end-to-end | [velocity (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_velocity.md) | 7 | `f746/gimbal-openloop-3pwm_cs-foc_current-cascade-svpwm-perfect-none` | 3 velocity mean speed 2 -2 (limit 0.05) +1 more |
| STM32 end-to-end | [start-up, init (observer)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_sensor.md) | 4 | `f103/hub-observer-3pwm_cs-foc_current-cascade-sine-sense_errors-none` | run: the simulator stopped without a result (exit code -11): the sketch or the library crashed, see /home/runner/work/Arduino-FOC-sim/Arduino-FOC-sim/out/phased/lib/runs/f103__hub-observer-3pwm_cs-foc |
| STM32 end-to-end | [tune (observer)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 2 | `f103/gimbal-observer-3pwm_cs-estimated_current-cascade-svpwm-perfect-none` | 1 tune gains: gains not printed |
| STM32 end-to-end | [torque (magnetic)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_torque.md) | 1 | `f103/drone-magnetic-3pwm_cs-foc_current-cascade_ff-sine-sense_errors-none` | p2 P2 foc_current 1 iq: never settled within 0.308 of 1 +1 more |
| STM32 end-to-end | [tune (magnetic_i2c)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 1 | `f103/hub-magnetic_i2c-3pwm_cs-foc_current-cascade-svpwm-perfect-none` | p0 P1 iq step iq: never settled within 0.201 of 1 |
| STM32 end-to-end | [tune (magnetic_pwm)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_tune.md) | 1 | `l476/gimbal-magnetic_pwm-3pwm_cs-foc_current-cascade-svpwm-perfect-none` | p0 P1 iq step iq: never settled within 0.0319 of 0.2 |
| STM32 end-to-end | [velocity (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_velocity.md) | 1 | `f446/drone-hall-3pwm_cs-foc_current-cascade-sine-perfect-load_step` | 3 velocity mean speed 30 -30 (limit 0.6) +2 more |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Low-side current sense on STM32, 6PWM without a timer for the ADC](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_stm32_current_sense_six_pwm.md) | 2 | `stm32_current_sense_six_pwm/f103_six_pwm_no_timer` | STM32, low-side current sense with a 6PWM driver whose timers cannot start the ADC: the search of a timer tests the end of the list after reading beyond it (timers_handle[tim_num] != NP && tim_num &lt; 6), and the compiler then drops this test, also at -Os for a Cortex-M3. What follows the six timers is read as timers; with two timers the program can stop there. A 3PWM driver is refused as it must be |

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
