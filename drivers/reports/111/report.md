# [#111](https://github.com/simplefoc/Arduino-FOC-drivers/pull/111) Forward the configured PWM frequency in both STM32 input drivers

By ckl123456-ctrl. Commit `42719f256a`, tested on 2026-12-30.

- Merges into dev `1f67e02e68`: yes
- Compiles: yes
- Played with the main library, dev `ae7b3add93`; only the tests that use what it changes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/targeted.md) | 24 | 0 | 10 |

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [PWM sensors measured by a timer of an STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/tests/targeted_stm32_pwm_input.md) | 10 | `stm32_pwm_input/f103_200_Hz` | STM32MagneticSensorPWM (Arduino-FOC-drivers): the frequency given to the constructor is not passed on to STM32PWMInput, which always takes 1 kHz. A slower signal overflows a 16-bit timer, the angle is wrong |

## Files changed

- `src/comms/stm32speeddir/STM32SpeedDirInput.cpp`
- `src/encoders/stm32pwmsensor/STM32MagneticSensorPWM.cpp`
- `src/utilities/stm32pwm/STM32PWMInput.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --repo simplefoc/Arduino-FOC-drivers --prs 111`
