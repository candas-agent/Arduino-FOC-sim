# [#598](https://github.com/simplefoc/Arduino-FOC/pull/598) Commander: parse once, improve parsing

By Moddingear. Commit `a8ec842d4d`, tested on 2026-12-24.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/targeted.md) | 628 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/phased.md) | 1837 | 1 | 0 |

846 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| end-to-end | [tune (magnetic_analog)](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/step_tune.md) | 1 | `phased/drone-magnetic_analog-3pwm_cs-voltage-cascade_ff-svpwm-motor_values-none@commander` | overcurrent (peak 33.7375) +4 more |

## What fails on dev and passes with this change

Nothing.

## Files changed

- `src/communication/Commander.cpp`
- `src/communication/Commander.h`
- `src/communication/commands.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 598 --phased`
