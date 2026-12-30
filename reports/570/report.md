# [#570](https://github.com/simplefoc/Arduino-FOC/pull/570) Fix typos and stale documentation comments (comments/docs only)

By stijncarelsbergh. Commit `e0b1b41d3b`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/targeted.md) | 862 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/phased.md) | 1837 | 0 | 1 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/low_side.md) | 773 | 1 | 0 |

789 of the 847 simulations of the examples compared give the same numbers as dev.

1 of the 1 low-side runs that break do not break with the inline sense of the end-to-end suite.

## What passes on dev and fails with this change

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| low-side | [start-up, zero (encoder)](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/step_sensor.md) | 1 | `phased/gimbal_load-encoder-3pwm_cs-voltage-nocascade-sine-cogging-none` | align setup zero zero_error 0.05892 (dev 0.005774) |

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/4a1307d308da7b73fb2887d63b1bea22260ad035/docs/tests/sensor_encoder.md) | 1 | `phased/drone-encoder-3pwm-estimated_current-nocascade-svpwm-cogging-none` | failed on dev |

## Files changed

- `README.md`
- `examples/hardware_specific_examples/B_G431B_ESC1/B_G431B_ESC1.ino`
- `examples/hardware_specific_examples/Bluepill_examples/encoder/bluepill_position_control/bluepill_position_control.ino`
- `examples/hardware_specific_examples/Bluepill_examples/magnetic_sensor/bluepill_position_control/bluepill_position_control.ino`
- `examples/hardware_specific_examples/DRV8302_driver/3pwm_example/encoder/full_control_serial/full_control_serial.ino`
- `examples/hardware_specific_examples/DRV8302_driver/6pwm_example/encoder/full_control_serial/full_control_serial.ino`
- `examples/hardware_specific_examples/DRV8302_driver/esp32_current_control_low_side/esp32_current_control_low_side.ino`
- `examples/hardware_specific_examples/DRV8302_driver/stm32_current_control_low_side/stm32_current_control_low_side.ino`
- `examples/hardware_specific_examples/DRV8302_driver/teensy4_current_control_low_side/teensy4_current_control_low_side.ino`
- `examples/hardware_specific_examples/ESP32/encoder/esp32_position_control/esp32_position_control.ino`
- `examples/hardware_specific_examples/ESP32/magnetic_sensor/esp32_position_control/esp32_position_control.ino`
- `examples/hardware_specific_examples/HMBGC_example/position_control/position_control.ino`
- `examples/hardware_specific_examples/HMBGC_example/voltage_control/voltage_control.ino`
- `examples/hardware_specific_examples/Odrive_examples/odrive_example_encoder/odrive_example_encoder.ino`
- `examples/hardware_specific_examples/Odrive_examples/odrive_example_spi/odrive_example_spi.ino`
- `examples/hardware_specific_examples/SAMD_examples/README.md`
- `examples/hardware_specific_examples/SimpleFOC-PowerShield/version_v02/single_full_control_example/single_full_control_example.ino`
- `examples/hardware_specific_examples/SimpleFOCMini/angle_control/angle_control.ino`
- `examples/hardware_specific_examples/SimpleFOCShield/version_v1/double_full_control_example/double_full_control_example.ino`
- `examples/hardware_specific_examples/SimpleFOCShield/version_v1/single_full_control_example/single_full_control_example.ino`
- `examples/hardware_specific_examples/SimpleFOCShield/version_v2/double_full_control_example/double_full_control_example.ino`
- `examples/hardware_specific_examples/SimpleFOCShield/version_v2/single_full_control_example/single_full_control_example.ino`
- `examples/hardware_specific_examples/SimpleFOCShield/version_v3/single_full_control_example/single_full_control_example.ino`
- `examples/hardware_specific_examples/Teensy/Teensy3/open_loop_velocity_6pwm/open_loop_velocity_6pwm.ino`
- `examples/hardware_specific_examples/Teensy/Teensy4/open_loop_velocity_6pwm/open_loop_velocity_6pwm.ino`
- `examples/motion_control/custom_motion_control/custom_motion_control.ino`
- `examples/motion_control/open_loop_motor_control/open_loop_position_example/open_loop_position_example.ino`
- `examples/motion_control/position_motion_control/encoder/angle_control/angle_control.ino`
- `examples/motion_control/position_motion_control/hall_sensor/angle_control/angle_control.ino`
- `examples/motion_control/position_motion_control/magnetic_sensor/angle_control/angle_control.ino`
- `examples/motion_control/torque_control/encoder/current_control/current_control.ino`
- `examples/motion_control/torque_control/encoder/voltage_control/voltage_control.ino`
- `examples/motion_control/torque_control/hall_sensor/voltage_control/voltage_control.ino`
- `examples/motion_control/velocity_motion_control/encoder/velocity_control/velocity_control.ino`
- `examples/motion_control/velocity_motion_control/hall_sensor/velocity_control/velocity_control.ino`
- `examples/motion_control/velocity_motion_control/magnetic_sensor/velocity_control/velocity_control.ino`
- `examples/motor_commands_serial_examples/encoder/full_control_serial/full_control_serial.ino`
- `examples/motor_commands_serial_examples/hall_sensor/full_control_serial/full_control_serial.ino`
- `examples/motor_commands_serial_examples/magnetic_sensor/full_control_serial/full_control_serial.ino`
- `examples/osc_control_examples/README.md`
- ... 54 more

Played again on a computer: `python3 suite/upstream_prs.py --prs 570 --phased`
