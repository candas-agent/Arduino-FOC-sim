# [#616](https://github.com/simplefoc/Arduino-FOC/pull/616) Guard LowPassFilter/PID against zero/neg dt NaN, re-clamp after ramp, and keep timestamps synced

By AdoHaha. Commit `aa46d4e2fb`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 1 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 2 | 2 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 2 | 13 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/low_side.md) | 773 | 0 | 1 |

221 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [fuzz](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/fuzz.md) | 1 | `fuzz/edge_hub_hall/36` | overcurrent (peak 8.42485) |
| targeted | [SmoothingSensor and observer, top speed](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_drivers_top_speed.md) | 2 | `drivers_top_speed/drone_observer_top_speed_way1` | MXLEMMING observer, speed control, 70 % of the top speed: electrical angle [usual]: mean error 11.1 deg (limit 10), largest 12.2 deg at 1007 rad/s (limit 30) |
| end-to-end | [angle (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/step_angle.md) | 2 | `phased/drone-hall_smooth-3pwm_cs-foc_current-cascade-svpwm-perfect-none` | p9 P4 hold angle ripple_pp 0.467 (dev 0.2493) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Calculations](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_math.md) | 1 | `math/pid` | PIDController::reset() does not reset the time of the last call: when the sampling time is measured, the first step after it integrates over the whole pause (up to 0.5 s). enable() resets the controllers: a motor disabled for 0.4 s starts with a peak of current far above its limit |
| targeted | [Calculations, processor without FPU](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_math_no_fpu.md) | 1 | `math_no_fpu/pid` | PIDController::reset() does not reset the time of the last call: when the sampling time is measured, the first step after it integrates over the whole pause (up to 0.5 s). enable() resets the controllers: a motor disabled for 0.4 s starts with a peak of current far above its limit |
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_encoder.md) | 8 | `phased/nema17-encoder-hybrid-estimated_current-cascade_ff-sine-perfect-none` | failed on dev |
| end-to-end | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_hall_smooth.md) | 3 | `phased/gimbal_light-hall_smooth-3pwm_cs-dc_current-cascade_ff-svpwm-perfect-none` | failed on dev |
| end-to-end | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_hall.md) | 1 | `phased/drone-hall-3pwm_cs-dc_current-cascade_ff-svpwm-perfect-none` | a part of it: limits |
| end-to-end | [magnetic](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_magnetic.md) | 1 | `phased/drone-magnetic-3pwm_cs-dc_current-cascade_ff-sine-slow_mcu-none` | failed on dev |
| low-side | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/sensor_hall_smooth.md) | 1 | `phased/gimbal_light-hall_smooth-3pwm_cs_ac-dc_current-cascade_ff-sine-perfect-none` | failed on dev |

## Files changed

- `src/common/lowpass_filter.cpp`
- `src/common/pid.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 616 --phased`
