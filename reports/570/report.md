# [#570](https://github.com/simplefoc/Arduino-FOC/pull/570) Fix typos and stale documentation comments (comments/docs only)

By stijncarelsbergh. Commit `e0b1b41d3b`, tested on 2026-12-28.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/README.md) | 878 | 0 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/targeted.md) | 675 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/low_side.md) | 773 | 0 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_hall.md) | 1 | `angle_hall/gimbal_load/half@dead_time` | failed on dev |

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
