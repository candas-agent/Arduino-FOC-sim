# [#598](https://github.com/simplefoc/Arduino-FOC/pull/598) Commander: parse once, improve parsing

By Moddingear. Commit `a8ec842d4d`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/targeted.md) | 862 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/phased.md) | 1837 | 1 | 1 |

789 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| end-to-end | [tune (magnetic_analog)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_tune.md) | 1 | `phased/drone-magnetic_analog-3pwm_cs-voltage-cascade_ff-svpwm-motor_values-none@commander` | overcurrent (peak 33.7355) +4 more |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Monitoring and commands](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_serial.md) | 1 | `serial/bad_limits` | a part of it: Commander, current limit: still a limit [NaN], Commander, voltage limit: still a limit [NaN] |
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/sensor_encoder.md) | 1 | `phased/drone-encoder-3pwm-estimated_current-nocascade-svpwm-cogging-none` | failed on dev |

## Files changed

- `src/communication/Commander.cpp`
- `src/communication/Commander.h`
- `src/communication/commands.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 598 --phased`
