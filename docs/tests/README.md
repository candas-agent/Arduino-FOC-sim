# What each test does

Every test runs the SimpleFOC library on a computer, with a simulated board, sensor and motor. The same tests run on `dev` and
on the change being checked, and the results are compared. Each name below opens a short page in simple words.

## Library examples

Each test starts a sketch, sends it targets on the serial port, and measures what the simulated motor really does.

### Speed control

- [velocity_encoder](velocity_encoder.md)
- [velocity_hall](velocity_hall.md)
- [velocity_magnetic](velocity_magnetic.md)
- [velocity_i2c](velocity_i2c.md)
- [velocity_analog](velocity_analog.md)
- [velocity_pwm](velocity_pwm.md)
- [velocity_openloop](velocity_openloop.md)
- [encoder_500](encoder_500.md), [encoder_2048](encoder_500.md), [encoder_16384](encoder_500.md)
- [motion_downsample](motion_downsample.md)
- [trapezoid_150](trapezoid_150.md)
- [phase_resistance](phase_resistance.md)
- [smoothing_hall](smoothing_hall.md)
- [calibrated_magnetic](calibrated_magnetic.md)
- [mxlemming_hub](mxlemming_hub.md)

### Position control

- [angle_encoder](angle_encoder.md)
- [angle_hall](angle_hall.md)
- [angle_magnetic](angle_magnetic.md)
- [angle_openloop](angle_openloop.md)
- [custom_control](custom_control.md)

### Torque and current control

- [voltage_encoder](voltage_encoder.md), [voltage_hall](voltage_encoder.md), [voltage_magnetic](voltage_encoder.md)
- [current_encoder](current_encoder.md)

### Settings changed while running (Commander)

- [full_control_encoder](full_control_encoder.md), [full_control_hall](full_control_encoder.md), [full_control_magnetic](full_control_encoder.md)
- [full_control_magnetic_32](full_control_magnetic_32.md)
- [commander_cs_encoder](commander_cs_encoder.md)

### Hub motor and faults

- [edge_hub_hall](edge_hub_hall.md), [edge_hub_hall_dead_time](edge_hub_hall.md)
- [characterise_hub](characterise_hub.md)
- [skip_align_hub](skip_align_hub.md)
- [skip_align_hub_wrong_zero](skip_align_hub_wrong_zero.md), [skip_align_hub_wrong_dir](skip_align_hub_wrong_zero.md)
- [fuzz](fuzz.md)

### Start-up calibration

- [startup_gimbal_magnetic](startup_gimbal_magnetic.md), [startup_hub_magnetic](startup_gimbal_magnetic.md), [startup_drone_magnetic](startup_gimbal_magnetic.md)
- [startup_gimbal_encoder](startup_gimbal_encoder.md), [startup_hub_encoder](startup_gimbal_encoder.md), [startup_drone_encoder](startup_gimbal_encoder.md)
- [startup_gimbal_hall](startup_gimbal_hall.md), [startup_hub_hall](startup_gimbal_hall.md), [startup_drone_hall](startup_gimbal_hall.md)
- [startup_gimbal_magnetic_cs](startup_gimbal_magnetic_cs.md)

### Stepper motors

- [stepper_openloop](stepper_openloop.md), [stepper_openloop_position](stepper_openloop.md)
- [stepper_velocity_encoder](stepper_velocity_encoder.md), [stepper_velocity_magnetic](stepper_velocity_encoder.md), [stepper_velocity_magnetic_2pwm](stepper_velocity_encoder.md)
- [stepper_angle_magnetic](stepper_angle_magnetic.md)
- [stepper_voltage_magnetic](stepper_voltage_magnetic.md)
- [stepper_current_encoder](stepper_current_encoder.md), [stepper_current_lowside](stepper_current_encoder.md)
- [stepper_full_control_magnetic](stepper_full_control_magnetic.md)
- [hybrid_openloop](hybrid_openloop.md), [hybrid_velocity_magnetic](hybrid_openloop.md), [hybrid_current_encoder](hybrid_openloop.md), [hybrid_voltage_limit](hybrid_openloop.md)

## One function at a time

Short tests of a single calibration or calculation. The exact steps and limits are in [targeted.md](../targeted.md).

### Current measurement

- [Current sense, 3 sensors](targeted_current_sense_3.md), [Current sense, 2 sensors](targeted_current_sense_3.md)
- [Current sense, stepper](targeted_current_sense_stepper.md)
- [Current sense, hybrid stepper, 3 sensors](targeted_current_sense_hybrid_3.md), [Current sense, hybrid stepper, 2 sensors](targeted_current_sense_hybrid_3.md)
- [Current sense, noisy readings](targeted_current_sense_noise.md)
- [Current sense, functions of the user](targeted_generic_current_sense_motor.md)

### Start-up calibration

- [Motor wires, magnetic sensor](targeted_motor_wires_magnetic.md)
- [Hall and motor wires](targeted_motor_wires_hall.md)
- [Sensor alignment, I2C, analog and PWM](targeted_sensor_reversed.md)
- [Linear halls, sensor alignment](targeted_linear_hall_motor.md)
- [Calibration again (MFR)](targeted_calibrate_again.md)
- [From the open loop to the position control](targeted_leave_open_loop.md)
- [Encoder index search](targeted_encoder_index.md)
- [Rotor angle at power-up](targeted_start_angle.md)
- [Sensor alignment, trapezoidal modulation](targeted_trapezoidal_alignment.md)

### Drivers with six signals (6PWM)

- [6PWM driver outputs](targeted_six_pwm_driver.md)
- [6PWM driver, motor running](targeted_six_pwm_motor.md)
- [6PWM driver, current sense](targeted_six_pwm_current.md)
- [6PWM on STM32 timers](targeted_stm32_six_pwm.md)
- [Low-side current sense on STM32](targeted_stm32_current_sense.md), [Low-side current sense on the STM32H743](targeted_stm32_current_sense_h743.md), [Low-side current sense on the B-G431B-ESC1](targeted_stm32_current_sense_esc1.md), [Low-side current sense on STM32, 6PWM without a timer for the ADC](targeted_stm32_current_sense_six_pwm.md), [Low-side current sense on the STM32F103C8 and F405](targeted_stm32_current_sense_more.md), [Low-side current sense on the STM32F411](targeted_stm32_current_sense_f411.md), [Low-side current sense on the STM32G474](targeted_stm32_current_sense_g474.md)
- [In-line current sense and analogRead() on STM32](targeted_stm32_analog_read.md), [In-line current sense on STM32F0 and G0](targeted_stm32_analog_read_m0.md), [In-line current sense on the STM32F103C8, F405, F411 and G474](targeted_stm32_analog_read_more.md), [In-line current sense on an STM32F303](targeted_stm32_analog_read_f303.md)
- [Position sensors with interrupts on STM32](targeted_stm32_sensors.md), [Position sensors with interrupts on STM32F0 and G0](targeted_stm32_sensors_m0.md), [PWM sensors measured by a timer of an STM32](targeted_stm32_pwm_input.md), [Position sensors with interrupts on the STM32F103C8, F405, F411, G474 and F303](targeted_stm32_sensors_more.md), [PWM sensors measured by a timer of the STM32F103C8, F405, F411, G474 and F303](targeted_stm32_pwm_input_more.md)
- [Magnetic sensors on the SPI and I2C of an STM32](targeted_stm32_bus.md), [Magnetic sensors on the SPI and I2C of the STM32F103C8, F405, F411, G474 and F303](targeted_stm32_bus_more.md)
- [Serial port of an STM32](targeted_stm32_serial.md)
- [Emergency stop input of an STM32 timer](targeted_stm32_break.md), [Emergency stop by the comparators of an STM32G4](targeted_stm32_comparator.md), [Watchdog of an STM32](targeted_stm32_watchdog.md), [Emergency stop input on the STM32F103C8, F405, F411, G474 and F303](targeted_stm32_break_more.md)
- [Two motors on one STM32](targeted_stm32_two_motors.md), [Two motors on an STM32F405 and an STM32G474](targeted_stm32_two_motors_more.md), [Two motors on an STM32F103C8](targeted_stm32_two_motors_f103c8.md)
- [Current sense, low side](targeted_current_sense_low_side.md)
- [Low-side current sense, time to measure](targeted_low_side_window.md), [Low-side current sense, top speed](targeted_low_side_top_speed.md), [Low-side current sense, enable](targeted_low_side_enable.md)

### GD32

- [PWM and low-side current sense of a GD32F130](targeted_gd32_motor.md), [analogRead() and analogWrite() of a GD32F130](targeted_gd32_analog.md), [Emergency stop input of a GD32F130](targeted_gd32_stop.md)
- [Position sensors with interrupts on a GD32F130](targeted_gd32_sensors.md), [Magnetic sensors on the SPI and I2C of a GD32F130](targeted_gd32_bus.md)

### Arduino Uno and Mega

- [PWM of the ESP32 and ESP32-S3](targeted_esp32_pwm.md), [PWM of the ESP32 made by the LEDC peripheral](targeted_esp32_pwm_ledc.md), [6PWM of the ESP32, dead time made by the program](targeted_esp32_pwm_software.md), [PWM of the ESP32-C3](targeted_esp32_pwm_c3.md), [PWM of the ESP32-C6](targeted_esp32_pwm_c6.md)
- [Current sense of the ESP32 and ESP32-S3](targeted_esp32_current.md), [Low-side current sense of the ESP32, 6PWM with the dead time made by the program](targeted_esp32_current_software.md), [Current sense of the ESP32 with the LEDC peripheral](targeted_esp32_current_ledc.md), [Current sense of the ESP32-C3](targeted_esp32_current_c3.md), [Current sense of the ESP32-C6](targeted_esp32_current_c6.md)
- [Calculations on an Arduino Mega](targeted_avr_numbers.md), [Clock of an Arduino Uno and Mega](targeted_avr_clock.md)
- [Motor on an Arduino Uno and Mega](targeted_avr_motor.md), [Hall sensors on an Arduino Mega](targeted_avr_halls.md), [Current sense on an Arduino Uno and Mega](targeted_avr_current.md)

### Sensors of the drivers library, motor at high speed

- [SmoothingSensor and observer, top speed](targeted_drivers_top_speed.md)

### Calculations, without a motor

- [Calculations](targeted_math.md)
- [Calculations, processor without FPU](targeted_math_no_fpu.md)
- [Extreme values and accuracy](targeted_extremes.md)
- [Macros with integers](targeted_integer_macros.md)
- [Monitoring and commands](targeted_serial.md)
- [Feed-forward, open loop, stop and limits](targeted_torque_loop.md)
- [Sensorless observer](targeted_observer.md), [Sensorless observer, position and speed](targeted_observer_motion.md)
- [SmoothingSensor](targeted_smoothing.md)

### Position sensors, without a motor

- [Position and speed of the sensors](targeted_sensors.md)
- [Linear halls, position and speed](targeted_linear_hall.md)
- [Steps and direction, functions of the user](targeted_user_functions.md)
- [Angle sensors of the drivers library](targeted_driver_sensors.md)
- [Utility examples of the library](targeted_utility_examples.md)
- [SPI sensor](targeted_read_spi.md)
- [I2C sensor](targeted_read_i2c.md)
- [I2C sensor, faults](targeted_read_i2c_faults.md)
- [I2C bus check](targeted_read_i2c_bus.md)
- [Analog sensor](targeted_read_analog.md)
- [PWM sensor](targeted_read_pwm.md)
- [PWM sensor, faults](targeted_read_pwm_faults.md)
- [PWM sensor, clock overflow](targeted_read_pwm_clock.md)

### Drivers library, without a motor

- [Gate driver chips of the drivers library](targeted_gate_drivers.md)
- [Registers, telemetry and settings of the drivers library](targeted_driver_comms.md)
- [Small classes of the drivers library](targeted_driver_utilities.md)

## From start-up to the limits

One sketch plays the whole life of a motor, step by step, on about 1800 combinations of motor, sensor, driver and
settings. When a step fails, the next ones are not judged, because they would mostly show the consequences. The exact
combinations and limits are in [phased.md](../phased.md). About 770 of them can be played again [with a low-side current sense](low_side.md), and 111 [on a simulated STM32](stm32_end_to_end.md). About 900 others play [faults, trapezoidal control, the measurement of the motor and long runs](special.md).

### The steps

- [Compiling](step_build.md)
- [Start-up, position sensor](step_sensor.md)
- [Start-up, current sensors](step_current.md)
- [Measuring the motor](step_charac.md)
- [Tuning the current control](step_tune.md)
- [Torque](step_torque.md)
- [Speed](step_velocity.md)
- [Position](step_angle.md)
- [Following a moving position](step_ff.md)
- [Limits](step_limits.md)
- [Faults](step_fault.md)
- [Long run](step_endurance.md)

### The sensors

- [hall](sensor_hall.md)
- [hall_smooth](sensor_hall_smooth.md)
- [encoder](sensor_encoder.md)
- [magnetic](sensor_magnetic.md)
- [magnetic_i2c](sensor_magnetic_i2c.md)
- [magnetic_analog](sensor_magnetic_analog.md)
- [magnetic_pwm](sensor_magnetic_pwm.md)
- [observer](sensor_observer.md)
- [openloop](sensor_openloop.md)
