# [#110](https://github.com/simplefoc/Arduino-FOC-drivers/pull/110) Clamp STM32 PWM sensor ticks before converting to an angle

By ckl123456-ctrl. Commit `2ba12d3540`, tested on 2026-12-30.

- Merges into dev `1f67e02e68`: yes
- Compiles: yes
- Played with the main library, dev `ae7b3add93`; only the tests that use what it changes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/targeted.md) | 24 | 0 | 5 |

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [PWM sensors measured by a timer of an STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/tests/targeted_stm32_pwm_input.md) | 5 | `stm32_pwm_input/f103_short_pulse` | STM32MagneticSensorPWM (Arduino-FOC-drivers): a pulse shorter than min_ticks, by one tick is enough, gives a negative number in an unsigned one: an angle of hundreds of thousands of radians |

## Files changed

- `src/encoders/stm32pwmsensor/STM32MagneticSensorPWM.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --repo simplefoc/Arduino-FOC-drivers --prs 110`
