# [#598](https://github.com/simplefoc/Arduino-FOC/pull/598) Commander: parse once, improve parsing

By Moddingear. Commit `a8ec842d4d`, tested on 2026-12-28.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/README.md) | 878 | 0 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/targeted.md) | 675 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/phased.md) | 1837 | 1 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| end-to-end | [tune (magnetic_analog)](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/step_tune.md) | 1 | `phased/drone-magnetic_analog-3pwm_cs-voltage-cascade_ff-svpwm-motor_values-none@commander` | overcurrent (peak 33.7355) +4 more |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_hall.md) | 1 | `angle_hall/gimbal_load/half@dead_time` | failed on dev |
| targeted | [Monitoring and commands](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/targeted_serial.md) | 1 | `serial/bad_limits` | a part of it: Commander, current limit: still a limit [NaN], Commander, voltage limit: still a limit [NaN] |

## Files changed

- `src/communication/Commander.cpp`
- `src/communication/Commander.h`
- `src/communication/commands.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 598 --phased`
