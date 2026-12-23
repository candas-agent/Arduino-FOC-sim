# [#469](https://github.com/simplefoc/Arduino-FOC/pull/469) Fix hall sensor velocity estimation

By ahughesattomra. Commit `248f9fea2c`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/README.md) | 877 | 9 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/targeted.md) | 619 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/phased.md) | 1837 | 3 | 5 |

717 of the 877 simulations of the examples give exactly the same numbers as dev.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| examples | [velocity_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/velocity_hall.md) | 3 | `velocity_hall/gimbal/fast@hall_errors` | p3 T0 speed settling_time 0.356 (dev 0.147) |
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/angle_hall.md) | 2 | `angle_hall/gimbal/small@dead_time` | p3 T-0.1 angle ripple_pp 0.2641 (dev 0.1847) +3 more |
| examples | [fuzz](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/fuzz.md) | 1 | `fuzz/edge_hub_hall/29` | overcurrent (peak 14.4502) |
| examples | [motion_downsample](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/motion_downsample.md) | 1 | `motion_downsample/gimbal_load/ramp@hall_errors` | p3 ramp to 0 speed settling_time 0.377 (dev 0.135) +1 more |
| examples | [smoothing_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/smoothing_hall.md) | 1 | `smoothing_hall/velocity@hall_errors` | p5 S1 speed ripple_pp 0.2562 (dev 0.2053) |
| examples | [startup_drone_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/startup_gimbal_hall.md) | 1 | `startup_drone_hall/alignment` | p2 M0 speed iq_rms 0.009333 (dev 0.001008) |
| end-to-end | [tune (hall_smooth)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_tune.md) | 2 | `phased/gimbal_light-hall_smooth-3pwm_cs-voltage-nocascade-svpwm-slow_mcu-none` | fails in: tune |
| end-to-end | [velocity (hall)](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/step_velocity.md) | 1 | `phased/gimbal_light-hall-3pwm_cs-foc_current-cascade_ff-sine-adc_10bit-none` | fails in: velocity |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [hall_smooth](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/sensor_hall_smooth.md) | 4 | `phased/gimbal-hall_smooth-3pwm_cs-estimated_current-nocascade-svpwm-hall_errors-none` | failed on dev |
| end-to-end | [hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/sensor_hall.md) | 1 | `phased/gimbal-hall-3pwm_cs_bc-estimated_current-cascade-svpwm-hall_errors-none` | failed on dev |

## Files changed

- `src/sensors/HallSensor.cpp`
- `src/sensors/HallSensor.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 469 --phased`
