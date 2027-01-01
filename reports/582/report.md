# [#582](https://github.com/simplefoc/Arduino-FOC/pull/582) fix(magnetic sensor pwm): scale the pulseIn() timeout with the PWM frequency

By stijncarelsbergh. Commit `80836f8532`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 0 | 2 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 0 | 0 |
| [STM32 end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/stm32_end_to_end.md) | 111 | 0 | 0 |

2703 of the 2826 tests were not played: their program is the same as with dev, byte for byte, so their result is too.

847 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [PWM sensor](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_read_pwm.md) | 2 | `read_pwm/interrupts0_mp_freq920` | a part of it: PWM, no interrupt, constructor with the frequency: angle [920 Hz] |

## Files changed

- `src/sensors/MagneticSensorPWM.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 582 --phased`
