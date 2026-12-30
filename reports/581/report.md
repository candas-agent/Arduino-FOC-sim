# [#581](https://github.com/simplefoc/Arduino-FOC/pull/581) fix(open loop): store the signed shaft velocity in angleOpenloop()

By stijncarelsbergh. Commit `482ba92920`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/targeted.md) | 862 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/phased.md) | 1837 | 6 | 1 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/low_side.md) | 773 | 5 | 0 |

789 of the 847 simulations of the examples compared give the same numbers as dev.

1 of the 5 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| end-to-end | [angle (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_angle.md) | 6 | `phased/hub-openloop-3pwm-estimated_current-cascade-sine-perfect-none` | p5 P4 move -1.8 angle delta_error 1.763 (limit 0.25) +3 more |
| low-side | [angle (openloop)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_angle.md) | 4 | `phased/hub-openloop-3pwm_cs-estimated_current-cascade-sine-perfect-none` | p5 P4 move -1.8 angle delta_error 1.763 (limit 0.25) +3 more |
| low-side | [start-up, zero (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_sensor.md) | 1 | `phased/gimbal_load-encoder-3pwm_cs-voltage-nocascade-sine-cogging-none` | align setup zero zero_error 0.05892 (dev 0.005774) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Feed-forward, open loop, stop and limits](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/targeted_torque_loop.md) | 1 | `torque_loop/open_loop` | angleOpenloop() gives shaft_velocity the value of velocity_limit, also when the motor turns backward |
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/sensor_encoder.md) | 1 | `phased/drone-encoder-3pwm-estimated_current-nocascade-svpwm-cogging-none` | failed on dev |

## Files changed

- `src/common/base_classes/FOCMotor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 581 --phased`
