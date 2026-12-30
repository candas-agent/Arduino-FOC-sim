# [#112](https://github.com/simplefoc/Arduino-FOC-drivers/pull/112) Reset STM32HWEncoder velocity history after setCurrentAngle()

By ckl123456-ctrl. Commit `6bbf8ace45`, tested on 2026-12-30.

- Merges into dev `1f67e02e68`: yes
- Compiles: yes
- Played with the main library, dev `ae7b3add93`; only the tests that use what it changes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/targeted.md) | 54 | 0 | 6 |

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Position sensors with interrupts on STM32](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/tests/targeted_stm32_sensors.md) | 6 | `stm32_sensors/f103_irq_hw_encoder_set_angle` | STM32HWEncoder::setCurrentAngle() (Arduino-FOC-drivers) leaves the angle of the last speed as it was: the next getVelocity() takes the change for a movement, thousands of rad/s for a motor that stands still |

## Files changed

- `src/encoders/stm32hwencoder/STM32HWEncoder.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --repo simplefoc/Arduino-FOC-drivers --prs 112`
