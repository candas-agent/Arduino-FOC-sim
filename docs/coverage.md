<!-- written by suite/coverage.py from coverage.yaml: change that file -->
# What is covered, and what is not

What the simulator plays of SimpleFOC `dev`, and what it does not. A test on a simulated board does not prove that a real board works: the limits common to all are [below](#never).

- **✅ with a motor**: the code runs, a simulated motor turns and its motion is measured
- **🔹 without a motor**: the code runs, and what it calculates or writes in the registers is checked
- **❌ not played**: a pull request that changes only this is *not testable here*

A check run with each change of this repository makes sure that the tests named here exist, and that every file of the two libraries is in the list.

## The library, whatever the processor

| What | Played | Tests |
|---|---|---|
| Three-phase motor (`BLDCMotor`)<br>Every torque and motion mode, every modulation. Motors with a salient rotor or a magnetic saturation are not in the suites. | ✅ with a motor | [end-to-end](phased.md), [faults, long runs](phased.md#special), [angle_magnetic](tests/angle_magnetic.md), [angle_encoder](tests/angle_encoder.md), [angle_hall](tests/angle_hall.md), [angle_openloop](tests/angle_openloop.md), 30 more |
| Stepper motors (`StepperMotor`, `HybridStepperMotor`) | ✅ with a motor | [end-to-end](phased.md), [stepper_openloop](tests/stepper_openloop.md), [stepper_velocity_encoder](tests/stepper_velocity_encoder.md), [stepper_angle_magnetic](tests/stepper_angle_magnetic.md), [stepper_voltage_magnetic](tests/stepper_voltage_magnetic.md), [stepper_full_control_magnetic](tests/stepper_full_control_magnetic.md), 4 more |
| Drivers 3PWM, 6PWM, stepper 2PWM and 4PWM | ✅ with a motor | [end-to-end](phased.md), [end-to-end on a simulated processor](tests/stm32_end_to_end.md), [six_pwm_driver](tests/targeted_six_pwm_driver.md), [six_pwm_motor](tests/targeted_six_pwm_motor.md), [six_pwm_current](tests/targeted_six_pwm_current.md) |
| Current sense, in-line and low side<br>Any order and sign of the sensors. The electrical noise of the switching is not simulated. | ✅ with a motor | [end-to-end](phased.md), [end-to-end, low side](tests/low_side.md), [current_sense_3](tests/targeted_current_sense_3.md), [current_sense_noise](tests/targeted_current_sense_noise.md), [current_sense_low_side](tests/targeted_current_sense_low_side.md), [low_side_window](tests/targeted_low_side_window.md), 3 more |
| Encoder and hall sensors | ✅ with a motor | [end-to-end](phased.md), [encoder_500](tests/encoder_500.md), [encoder_index](tests/targeted_encoder_index.md), [sensors](tests/targeted_sensors.md) |
| Magnetic sensors on SPI, I2C, analog and PWM | ✅ with a motor | [end-to-end](phased.md), [read_i2c](tests/targeted_read_i2c.md), [read_spi](tests/targeted_read_spi.md), [read_i2c_faults](tests/targeted_read_i2c_faults.md), [read_i2c_bus](tests/targeted_read_i2c_bus.md), [read_analog](tests/targeted_read_analog.md), 4 more |
| Sensor and current sense made of functions of the user (`GenericSensor`, `GenericCurrentSense`) | ✅ with a motor | [user_functions](tests/targeted_user_functions.md), [generic_current_sense_motor](tests/targeted_generic_current_sense_motor.md) |
| PID, filter, calculations, clock | ✅ with a motor | [end-to-end](phased.md), [math](tests/targeted_math.md), [math_no_fpu](tests/targeted_math_no_fpu.md), [integer_macros](tests/targeted_integer_macros.md), [extremes](tests/targeted_extremes.md) |
| `Commander`, monitoring, debug messages | ✅ with a motor | [full_control_hall](tests/full_control_encoder.md), [full_control_magnetic_32](tests/full_control_magnetic_32.md), [commander_cs_encoder](tests/commander_cs_encoder.md), [serial](tests/targeted_serial.md) |
| Step and direction input (`StepDirListener`) | 🔹 without a motor | [user_functions](tests/targeted_user_functions.md) |

## The code of each processor

| What | Played | Tests |
|---|---|---|
| STM32 F1, F3, F4, F7, G4, H7, L4, and the B-G431B-ESC1<br>F103 (RE and C8), F303, F405, F411, F446, F746, G431, G474, H723, H743 and L476, with the STM32 Arduino core 2.7.1 or 3.1.0. The library has no low-side sense for the F3. See [the simulated STM32](stm32.md). | ✅ with a motor | [end-to-end on a simulated processor](tests/stm32_end_to_end.md), [stm32_six_pwm](tests/targeted_stm32_six_pwm.md), [stm32_current_sense](tests/targeted_stm32_current_sense.md), [stm32_current_sense_h743](tests/targeted_stm32_current_sense_h743.md), [stm32_current_sense_more](tests/targeted_stm32_current_sense_more.md), [stm32_current_sense_f411](tests/targeted_stm32_current_sense_f411.md), 22 more |
| STM32 F0, G0<br>They only use the code common to all the STM32. No low-side current sense in the library. | 🔹 without a motor | [stm32_analog_read_m0](tests/targeted_stm32_analog_read_m0.md), [stm32_sensors_m0](tests/targeted_stm32_sensors_m0.md) |
| GD32F130, with its own Arduino core<br>The library has no code for it. A motor turns with a version that has some (`src/drivers/hardware_specific/gd32`). See [the simulated GD32F130](gd32.md). | 🔹 without a motor | [gd32_sensors](tests/targeted_gd32_sensors.md), [gd32_motor](tests/targeted_gd32_motor.md), [gd32_stop](tests/targeted_gd32_stop.md), [gd32_analog](tests/targeted_gd32_analog.md), [gd32_bus](tests/targeted_gd32_bus.md) |
| Other STM32 families (L0, L1, G0B, U5, WB...)<br>They also use the code common to all the STM32, which is played on the others. | ❌ not played |  |
| ESP32, ESP32-S3, ESP32-C3, ESP32-C6<br>See [the simulated ESP32](esp32.md). | ✅ with a motor | [end-to-end on a simulated processor](tests/stm32_end_to_end.md), [esp32_pwm](tests/targeted_esp32_pwm.md), [esp32_pwm_ledc](tests/targeted_esp32_pwm_ledc.md), [esp32_pwm_software](tests/targeted_esp32_pwm_software.md), [esp32_pwm_c3](tests/targeted_esp32_pwm_c3.md), [esp32_pwm_c6](tests/targeted_esp32_pwm_c6.md), 5 more |
| ESP32-S2, H2, C5, P4<br>The S2 uses the same code as the C3 (LEDC). | ❌ not played |  |
| Arduino Uno and Mega<br>The program of the chip, in an emulator. See [other processors](chips.md). | ✅ with a motor | [avr_numbers](tests/targeted_avr_numbers.md), [avr_clock](tests/targeted_avr_clock.md), [avr_motor](tests/targeted_avr_motor.md), [avr_halls](tests/targeted_avr_halls.md), [avr_current](tests/targeted_avr_current.md) |
| Arduino Leonardo and Micro (ATmega32U4) | ❌ not played |  |
| RP2040 (Raspberry Pi Pico) | ❌ not played |  |
| SAMD21, SAMD51 | ❌ not played |  |
| Teensy 3 and 4 | ❌ not played |  |
| nRF52, ESP8266, Arduino Due, Portenta H7, Renesas, Silicon Labs, Zephyr | ❌ not played |  |

## Arduino-FOC-drivers

| What | Played | Tests |
|---|---|---|
| Sensorless observer (MXLEMMING) | ✅ with a motor | [end-to-end](phased.md), [mxlemming_hub](tests/mxlemming_hub.md), [observer](tests/targeted_observer.md), [observer_motion](tests/targeted_observer_motion.md), [drivers_top_speed](tests/targeted_drivers_top_speed.md) |
| `SmoothingSensor` | ✅ with a motor | [end-to-end](phased.md), [smoothing_hall](tests/smoothing_hall.md), [smoothing](tests/targeted_smoothing.md), [drivers_top_speed](tests/targeted_drivers_top_speed.md) |
| `CalibratedSensor` | ✅ with a motor | [calibrated_magnetic](tests/calibrated_magnetic.md) |
| Linear halls | ✅ with a motor | [linear_hall_motor](tests/targeted_linear_hall_motor.md), [linear_hall](tests/targeted_linear_hall.md) |
| Encoder, PWM and step inputs made by the timers of an STM32 | 🔹 without a motor | [stm32_sensors](tests/targeted_stm32_sensors.md), [stm32_pwm_input](tests/targeted_stm32_pwm_input.md) |
| The other angle sensors, chip by chip<br>Each against the registers and the frames of its datasheet. | 🔹 without a motor | [driver_sensors](tests/targeted_driver_sensors.md) |
| Gate driver chips DRV8316, DRV832x, DRV8376, TMC6200, and the SimpleFOC Nano board | 🔹 without a motor | [gate_drivers](tests/targeted_gate_drivers.md) |
| Registers by text, binary and I2C, telemetry, settings in an I2C memory | 🔹 without a motor | [driver_comms](tests/targeted_driver_comms.md) |
| `PreciseAngle`, `TrapezoidalPlanner`, `GenericVoltageSense` | 🔹 without a motor | [driver_utilities](tests/targeted_driver_utilities.md) |
| The rest of the drivers library<br>CAN bus, TLE5012B, low power encoder, encoder of the ESP32, CORDIC, settings in the flash of a processor, STSPIN32G4, brakes, Phoque boards, and everything for the RP2040 and the SAMD. | ❌ not played |  |

## Lines executed

| Code | Lines executed | |
|---|---|---|
| Arduino-FOC, the code common to all processors | 92 % | 2393 of 2609 |
| Arduino-FOC, the code of the STM32 and ESP32 | 81 % | 2067 of 2556 |
| Arduino-FOC, all of it | about 55 % | the processors never simulated count as 0 |
| Arduino-FOC-drivers, the files that are played | 84 % | 388 of 462 |
| Arduino-FOC-drivers, all of it | about 7 % |  |

Measured on 2027-01-01 on dev ae7b3add93, Arduino-FOC-drivers 1f67e02e68. A line executed is not a line checked: this only tells what no test reaches. The code of the Arduino Uno and Mega is played in an emulator and not counted here.

## <a name="never"></a>What no test shows

- **The computing time**: the duration of `loop()` is a setting, not a measure. A change that makes the library slower is not seen.
- **The electrical noise** of the switching, a bad wiring, the heat of a real board.
- **The comparison with a real motor**: the motor model agrees with an independent circuit simulator and with formulas ([tests of the tool](../README.md#testing-the-tool)). Its comparison with real boards is not published yet.
- **The absence of bugs**: a mode can be played and still hide a bug in a combination that nobody tried. The known ones are in the [list of bugs](https://candas-agent.github.io/Arduino-FOC-sim/bugs/).
