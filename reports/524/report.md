# [#524](https://github.com/simplefoc/Arduino-FOC/pull/524) Fix potential undefined behavior in sin/cos

By dekutree64. Commit `fd34b4a5f4`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 0 | 30 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 0 | 6 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 0 | 229 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/low_side.md) | 773 | 0 | 73 |

847 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [stepper_openloop_position](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/stepper_openloop.md) | 16 | `stepper_openloop_position/nema17/small` | failed on dev |
| examples | [angle_openloop](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/angle_openloop.md) | 14 | `angle_openloop/gimbal/half` | failed on dev |
| targeted | [Calculations](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_math.md) | 2 | `math/park` | a part of it: Park (getFOCCurrents) [negative angle], getDCCurrent: sign of iq [negative angle] |
| targeted | [Calculations, processor without FPU](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_math_no_fpu.md) | 2 | `math_no_fpu/park` | a part of it: Park (getFOCCurrents) [negative angle], getDCCurrent: sign of iq [negative angle] |
| targeted | [Extreme values and accuracy](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_extremes.md) | 2 | `extremes/angles` | a part of it: _sin [negative], _cos [negative], _sincos, sine [negative], _sincos, cosine [negative] |
| end-to-end | [openloop](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_openloop.md) | 229 | `phased/drone-openloop-3pwm-estimated_current-cascade-sine-perfect-none` | failed on dev |
| low-side | [openloop](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_openloop.md) | 73 | `phased/drone-openloop-3pwm_cs-dc_current-cascade-sine-perfect-none` | failed on dev |

## Files changed

- `src/common/foc_utils.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 524 --phased`
