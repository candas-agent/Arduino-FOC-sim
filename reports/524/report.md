# [#524](https://github.com/simplefoc/Arduino-FOC/pull/524) Fix potential undefined behavior in sin/cos

By dekutree64. Commit `fd34b4a5f4`, tested on 2026-12-24.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: pass

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/README.md) | 877 | 0 | 30 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/targeted.md) | 628 | 0 | 4 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/phased.md) | 1837 | 0 | 229 |

846 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [stepper_openloop_position](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/stepper_openloop.md) | 16 | `stepper_openloop_position/nema17/small` | failed on dev |
| examples | [angle_openloop](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/angle_openloop.md) | 14 | `angle_openloop/gimbal/half` | failed on dev |
| targeted | [Calculations](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/targeted_math.md) | 2 | `math/park` | a part of it: Park (getFOCCurrents) [negative angle], getDCCurrent: sign of iq [negative angle] |
| targeted | [Extreme values and accuracy](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/targeted_extremes.md) | 2 | `extremes/angles` | a part of it: _sin [negative], _cos [negative], _sincos, sine [negative], _sincos, cosine [negative] |
| end-to-end | [openloop](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/sensor_openloop.md) | 229 | `phased/drone-openloop-3pwm-estimated_current-cascade-sine-perfect-none` | failed on dev |

## Files changed

- `src/common/foc_utils.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 524 --phased`
