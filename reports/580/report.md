# [#580](https://github.com/simplefoc/Arduino-FOC/pull/580) fix(trapezoid commutation): non-centred modulation produced no output for Uq &lt; 0

By stijncarelsbergh. Commit `2f9e967087`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 0 | 2 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/low_side.md) | 773 | 0 | 0 |

908 of the 3488 tests were not played: their program is the same as with dev, byte for byte, so their result is too.

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Calculations](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_math.md) | 1 | `math/modulation` | a part of it: Trapezoid_120 pulled to 0: direction of the voltage within 30 deg [negative], Trapezoid_120 pulled to 0: direction of the voltage within 30 deg [several turns], Trapezoid_120 pulled to 0 |
| targeted | [Calculations, processor without FPU](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_math_no_fpu.md) | 1 | `math_no_fpu/modulation` | a part of it: Trapezoid_120 pulled to 0: direction of the voltage within 30 deg [negative], Trapezoid_120 pulled to 0: direction of the voltage within 30 deg [several turns], Trapezoid_120 pulled to 0 |

## Files changed

- `src/BLDCMotor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 580 --phased`
