# What each test does

Every test runs the SimpleFOC library on a PC, with a simulated board, sensor and motor. Nothing here is specific to one
version of the library: the same tests run on `dev` and on the change being checked, and the results are compared.

- [Library examples](#examples): the example sketches of the library, on several motors
- [One function at a time](#targeted): short tests of a single calibration or calculation
- [From start-up to the limits](#end-to-end): every combination of motor, sensor and driver, played from beginning to end

<a name="examples"></a>
## Library examples

Each test starts a sketch, sends it targets on the serial port, and measures what the simulated motor really does.

**What is always checked:** the sketch compiles, the start-up reports no error, the motor reaches each target in time and
stays there, and the current never becomes dangerous. The result must also be as good as on `dev`: not slower, not
rougher, with no larger overshoot.

**Words used below**

- *small motor*: a gimbal motor on 12 V, with a bare rotor or with a load.
- *hub motor*: a hoverboard wheel on 26 V. *Drone motor*: a small fast motor on 16 V. *Stepper*: a NEMA 17 on 12 V.
- *Imperfect versions*: most tests are played again with a less perfect motor or board: uneven torque, wrong motor
  values, badly placed hall sensors, a slow processor, noisy current readings.

### Speed control

<a name="examples-velocity_encoder"></a>
**`velocity_encoder`**

- Setup: An encoder with 8192 lines per turn and an index mark, on the small motor.
- What is asked: Speeds from 2 to 30 rad/s in both directions, sudden or gradual, then a stop. Other tests put the index mark elsewhere, or mount the encoder the other way round.
- What must happen: At start-up the motor must find the index mark and the right direction. It must then hold each speed.

<a name="examples-velocity_hall"></a>
**`velocity_hall`**

- Setup: Three hall sensors, on the small motor.
- What is asked: Speeds from 2 to 30 rad/s in both directions, sudden or gradual, then a stop.
- What must happen: The motor must hold each speed, although hall sensors only give a rough position.

<a name="examples-velocity_magnetic"></a>
**`velocity_magnetic`**

- Setup: A magnetic sensor read over SPI, on the small motor with three different rotors.
- What is asked: Speeds from 2 to 30 rad/s in both directions, sudden or gradual, then a stop.
- What must happen: The motor must hold each speed.

<a name="examples-velocity_i2c"></a>
**`velocity_i2c`**

- Setup: The same example with a magnetic sensor read over I2C, which is slower.
- What is asked: Speeds in both directions. In one test the sensor stops answering for a moment while the motor turns.
- What must happen: The motor must hold each speed, and find its speed again after the lost readings.

<a name="examples-velocity_analog"></a>
**`velocity_analog`**

- Setup: The same example with a magnetic sensor that gives its angle as a voltage.
- What is asked: Speeds in both directions, sudden or gradual.
- What must happen: The motor must hold each speed.

<a name="examples-velocity_pwm"></a>
**`velocity_pwm`**

- Setup: The same example with a magnetic sensor that gives its angle as pulses.
- What is asked: Speeds in both directions. In one test some pulses are missing or read late.
- What must happen: The motor must hold each speed, and find its speed again after the lost pulses.

<a name="examples-velocity_openloop"></a>
**`velocity_openloop`**

- Setup: No sensor: the motor follows a turning magnetic field.
- What is asked: Low speeds in both directions, then a stop.
- What must happen: The motor must turn at the requested speed without slipping.

<a name="examples-encoder_500"></a><a name="examples-encoder_2048"></a><a name="examples-encoder_16384"></a>
**`encoder_500`, `encoder_2048`, `encoder_16384`**

- Setup: The encoder example with a coarse (500 lines per turn), usual (2048) or very fine (16384) encoder. The small motor drives a load.
- What is asked: Speeds of 2, 5, 10 and 30 rad/s, in both directions.
- What must happen: The motor must hold each speed. With 500 lines, the start-up calibration is checked too.

<a name="examples-motion_downsample"></a>
**`motion_downsample`**

- Setup: Hall sensors, with the motion control running only once every three loops.
- What is asked: Each new speed is given only once.
- What must happen: The new speed must not be lost.

<a name="examples-trapezoid_150"></a>
**`trapezoid_150`**

- Setup: Hall sensors, with the `Trapezoid_150` way of driving the phases.
- What is asked: Low speeds in both directions, then a stop.
- What must happen: The motor must hold each speed.

<a name="examples-phase_resistance"></a>
**`phase_resistance`**

- Setup: Hall sensors and no current measurement; the resistance of the motor is given in the sketch.
- What is asked: Speeds up to 30 rad/s in both directions.
- What must happen: The motor must hold each speed: the sketch then thinks in amps, and the library must turn them into the right voltage.

<a name="examples-smoothing_hall"></a>
**`smoothing_hall`**

- Setup: Hall sensors with the `SmoothingSensor` of the drivers library, which fills in the position between two edges.
- What is asked: Speeds of 5, 20 and -10 rad/s; then the smoothing is switched off and on while turning.
- What must happen: The motor must hold each speed, with no jump at the switch.

<a name="examples-calibrated_magnetic"></a>
**`calibrated_magnetic`**

- Setup: A magnetic sensor whose magnet is badly centred, with the `CalibratedSensor` of the drivers library.
- What is asked: 3 rad/s with the calibration, without it, then with it again.
- What must happen: The motor must turn clearly more smoothly with the calibration.

<a name="examples-mxlemming_hub"></a>
**`mxlemming_hub`**

- Setup: The hub motor without a position sensor: the position is worked out from the currents (MXLEMMING observer).
- What is asked: The motor is first spun up blindly, then controlled at 10, 11 and 8 rad/s.
- What must happen: The motor must hold each speed.

### Position control

<a name="examples-angle_encoder"></a>
**`angle_encoder`**

- Setup: An encoder, on the small motor with a light rotor.
- What is asked: Moves of half a turn and very small moves, both ways.
- What must happen: Each move must have the right size.

<a name="examples-angle_hall"></a>
**`angle_hall`**

- Setup: Hall sensors, on the small motor.
- What is asked: Moves of half a turn and very small moves, both ways.
- What must happen: Each move must have the right size, as far as hall sensors allow.

<a name="examples-angle_magnetic"></a>
**`angle_magnetic`**

- Setup: A magnetic sensor, on the small motor with a light rotor.
- What is asked: Moves of one turn, half a turn and very small ones. In one test the sensor is close to the end of its turn at power-up.
- What must happen: Each move must have the right size, and the motor must go to the requested angle, not one turn away.

<a name="examples-angle_openloop"></a>
**`angle_openloop`**

- Setup: No sensor: the motor follows the magnetic field.
- What is asked: Moves of half a turn and very small moves. One test sets the speed of a long move.
- What must happen: Each move must have the right size, at the requested speed.

<a name="examples-custom_control"></a>
**`custom_control`**

- Setup: An encoder and a current measurement; the motion is controlled by a function written in the sketch.
- What is asked: Several positions in a row.
- What must happen: The motor must reach each position: the library must really use the function of the sketch.

### Torque and current control

<a name="examples-voltage_encoder"></a><a name="examples-voltage_hall"></a><a name="examples-voltage_magnetic"></a>
**`voltage_encoder`, `voltage_hall`, `voltage_magnetic`**

- Setup: The motor with a load is driven by a simple voltage, with an encoder, hall sensors or a magnetic sensor.
- What is asked: 1 V, -1 V, then 0 V.
- What must happen: The motor must settle at the same speeds as on `dev`.

<a name="examples-current_encoder"></a>
**`current_encoder`**

- Setup: An encoder and a current measurement, on the small motor with a load.
- What is asked: Small currents in both directions, then 0. Other tests start with the rotor elsewhere, or the encoder mounted the other way round.
- What must happen: The current in the motor must be the requested one, and the start-up must find the right position and direction.

### Settings changed while running (Commander)

<a name="examples-full_control_encoder"></a><a name="examples-full_control_hall"></a><a name="examples-full_control_magnetic"></a>
**`full_control_encoder`, `full_control_hall`, `full_control_magnetic`**

- Setup: The example that accepts commands on the serial port, with an encoder, hall sensors or a magnetic sensor.
- What is asked: Position, speed and torque control one after the other. Depending on the sensor, also: every setting read, changed and read back; a new calibration while running; 15 minutes of turning.
- What must happen: The motor must follow in every mode, each reply must be the right one, and nothing may drift after thousands of turns.

<a name="examples-full_control_magnetic_32"></a>
**`full_control_magnetic_32`**

- Setup: The same example, with numbers stored as on a real 32-bit board.
- What is asked: 20 rad/s while the clock of the board goes back to zero, as it does every 71 minutes.
- What must happen: The motor must keep turning as if nothing had happened.

<a name="examples-commander_cs_encoder"></a>
**`commander_cs_encoder`**

- Setup: An encoder and a current measurement; everything is set with commands on the serial port.
- What is asked: The newer functions of the library: automatic tuning of the current control (also with missing or wrong values), current estimated instead of measured, position control without a speed loop, extra targets added by the user.
- What must happen: The tuning must give the right values, a wrong value must be refused, and the motor must keep running.

### Hub motor and faults

<a name="examples-edge_hub_hall"></a>
**`edge_hub_hall`**

- Setup: The hub motor with hall sensors and a current measurement.
- What is asked: Normal running first. Then one problem per test: a hall wire unplugged or swapped, a late loop, current sensors wired the wrong way, a change of mode at speed, a limit lowered.
- What must happen: What the library can correct must be corrected, the current must stay within its limit, and the motor must not run away.

<a name="examples-characterise_hub"></a>
**`characterise_hub`**

- Setup: The hub motor, whose resistance and inductance are measured by the library (`characteriseMotor()`).
- What is asked: The measured values are read back.
- What must happen: They must be within 20 % of the true values of the simulated motor.

<a name="examples-skip_align_hub"></a>
**`skip_align_hub`**

- Setup: The hub motor, with the result of an earlier calibration written in the sketch.
- What is asked: Speeds of 2, 10 and -5 rad/s.
- What must happen: The motor must run as after a normal calibration.

<a name="examples-skip_align_hub_wrong_zero"></a><a name="examples-skip_align_hub_wrong_dir"></a>
**`skip_align_hub_wrong_zero`, `skip_align_hub_wrong_dir`**

- Setup: The same, with a wrong position or a wrong direction written in the sketch.
- What is asked: The same speeds.
- What must happen: The motor cannot run properly. Only safety is checked: no excessive current, no invalid number.

<a name="examples-fuzz"></a>
**`fuzz`**

- Setup: Three sketches: the hub motor with hall sensors, and the small motor with hall sensors or a magnetic sensor.
- What is asked: Random events: new targets, changes of mode, motor switched off and on, supply drops, sudden loads, faults of the hall sensors. Each number is one random list, always the same.
- What must happen: Movement is not judged. The current must stay safe, no invalid number may appear and the sketch must report no error.

### Start-up calibration

<a name="examples-startup_gimbal_magnetic"></a><a name="examples-startup_hub_magnetic"></a><a name="examples-startup_drone_magnetic"></a>
**`startup_gimbal_magnetic`, `startup_hub_magnetic`, `startup_drone_magnetic`**

- Setup: A magnetic sensor on the small, hub or drone motor.
- What is asked: The library calibrates itself at start-up, with the sensor turned to several positions or mounted the other way round, and with motors of different resistance, inductance, speed constant and weight. On the drone motor, current sensors wired the wrong way are tried too.
- What must happen: The position and direction found must be the true ones of the simulated motor.

<a name="examples-startup_gimbal_encoder"></a><a name="examples-startup_hub_encoder"></a><a name="examples-startup_drone_encoder"></a>
**`startup_gimbal_encoder`, `startup_hub_encoder`, `startup_drone_encoder`**

- Setup: An encoder with an index mark, on the small, hub or drone motor.
- What is asked: The index mark is put at several places of the turn, the rotor starts at several angles, and the encoder is also mounted the other way round.
- What must happen: The motor must stop its search at the index mark, and find the true position and direction.

<a name="examples-startup_gimbal_hall"></a><a name="examples-startup_hub_hall"></a><a name="examples-startup_drone_hall"></a>
**`startup_gimbal_hall`, `startup_hub_hall`, `startup_drone_hall`**

- Setup: Hall sensors on the small, hub or drone motor.
- What is asked: The rotor starts at several angles. On the hub motor, current sensors wired the wrong way are tried too.
- What must happen: The position and direction found must be the true ones, as far as hall sensors allow.

<a name="examples-startup_gimbal_magnetic_cs"></a>
**`startup_gimbal_magnetic_cs`**

- Setup: A magnetic sensor and a current measurement, on the small motor.
- What is asked: The current sensors are wired correctly, then one or both the wrong way round.
- What must happen: The library must notice and correct it: the current in the motor must then be the requested one.

### Stepper motors

<a name="examples-stepper_openloop"></a><a name="examples-stepper_openloop_position"></a>
**`stepper_openloop`, `stepper_openloop_position`**

- Setup: A stepper without a sensor.
- What is asked: Low speeds in both directions, or moves of up to one turn.
- What must happen: The motor must follow without losing steps.

<a name="examples-stepper_velocity_encoder"></a><a name="examples-stepper_velocity_magnetic"></a><a name="examples-stepper_velocity_magnetic_2pwm"></a>
**`stepper_velocity_encoder`, `stepper_velocity_magnetic`, `stepper_velocity_magnetic_2pwm`**

- Setup: A stepper with a load, with an encoder or a magnetic sensor. The last one uses a driver with two PWM signals instead of four.
- What is asked: Speeds up to 10 rad/s in both directions, sudden or gradual, then a stop.
- What must happen: The motor must hold each speed.

<a name="examples-stepper_angle_magnetic"></a>
**`stepper_angle_magnetic`**

- Setup: A stepper with a magnetic sensor.
- What is asked: Moves of one turn, half a turn and very small ones.
- What must happen: Each move must have the right size.

<a name="examples-stepper_voltage_magnetic"></a>
**`stepper_voltage_magnetic`**

- Setup: A stepper with a load, driven by a simple voltage.
- What is asked: 1 V, -1 V, then 0 V.
- What must happen: The motor must settle at the same speeds as on `dev`.

<a name="examples-stepper_current_encoder"></a><a name="examples-stepper_current_lowside"></a>
**`stepper_current_encoder`, `stepper_current_lowside`**

- Setup: A stepper with an encoder and a current measurement on both coils. The second one can only measure the size of the current, not its direction.
- What is asked: Small currents in both directions. In some tests the current sensors are swapped or wired the wrong way round.
- What must happen: The library must correct the wiring, and the current in the motor must be the requested one.

<a name="examples-stepper_full_control_magnetic"></a>
**`stepper_full_control_magnetic`**

- Setup: A stepper with a magnetic sensor, controlled by commands on the serial port.
- What is asked: Position, speed and torque control; every setting read and changed; then a sudden load, a motor switched off and on, an unplugged coil, a supply drop.
- What must happen: The motor must follow in every mode and find its speed again after each problem.

<a name="examples-hybrid_openloop"></a><a name="examples-hybrid_velocity_magnetic"></a><a name="examples-hybrid_current_encoder"></a><a name="examples-hybrid_voltage_limit"></a>
**`hybrid_openloop`, `hybrid_velocity_magnetic`, `hybrid_current_encoder`, `hybrid_voltage_limit`**

- Setup: A stepper connected to a driver made for three-phase motors. It has no sensor, a magnetic sensor, or an encoder with a current measurement.
- What is asked: Low speeds or small currents in both directions. The last one asks for a speed that the supply cannot reach.
- What must happen: The motor must follow its targets; at the limit of the supply, the current must stay steady.

<a name="targeted"></a>
## One function at a time

These tests are short and independent. Each one looks at a single calibration or calculation, so a failure says which
function is wrong. Results are compared with the true state of the simulated motor. The exact steps and limits are in
[targeted.md](targeted.md).

### Current measurement

<a name="targeted-current_sense_3"></a><a name="targeted-current_sense_2"></a>
**Current sense, 3 sensors / Current sense, 2 sensors**

- What is tested: Three sensors, or two sensors on any two phases, wired in every order and every direction.
- What must happen: At start-up the library must find how they are really connected. Each reading must then be the true current, and the motor must get the requested current.

<a name="targeted-current_sense_stepper"></a>
**Current sense, stepper**

- What is tested: The two current sensors of a stepper, wired in every order and every direction.
- What must happen: Same checks as above.

<a name="targeted-current_sense_hybrid_3"></a><a name="targeted-current_sense_hybrid_2"></a>
**Current sense, hybrid stepper, 3 sensors / Current sense, hybrid stepper, 2 sensors**

- What is tested: The same for a stepper connected to a three-phase driver, with three or two sensors.
- What must happen: Same checks as above.

<a name="targeted-current_sense_noise"></a>
**Current sense, noisy readings**

- What is tested: Current sensors with noisy readings.
- What must happen: The zero of each sensor must still be found correctly.

### Start-up calibration

<a name="targeted-motor_wires_magnetic"></a>
**Motor wires, magnetic sensor**

- What is tested: The three motor wires connected in every order, with a magnetic sensor mounted either way round.
- What must happen: The library must find the true direction and position, and the motor must turn at the requested speed.

<a name="targeted-motor_wires_hall"></a>
**Hall and motor wires**

- What is tested: The hall sensor wires connected in every order, with the motor wires straight or swapped.
- What must happen: Same checks as above.

<a name="targeted-sensor_reversed"></a>
**Sensor alignment, I2C, analog and PWM**

- What is tested: Magnetic sensors read over I2C, as a voltage or as pulses, mounted either way round.
- What must happen: Same checks as above.

<a name="targeted-encoder_index"></a>
**Encoder index search**

- What is tested: An encoder with its index mark anywhere on the turn, mounted either way round.
- What must happen: The motor must find the mark; then the same checks as above.

<a name="targeted-start_angle"></a>
**Rotor angle at power-up**

- What is tested: The rotor stopped at any angle when the power comes on.
- What must happen: Same checks as above.

<a name="targeted-trapezoidal_alignment"></a>
**Sensor alignment, trapezoidal modulation**

- What is tested: The calibration done while a trapezoidal way of driving the phases is selected.
- What must happen: Same checks as above.

### Drivers with six signals (6PWM)

<a name="targeted-six_pwm_driver"></a>
**6PWM driver outputs**

- What is tested: The six transistors that drive the motor, without a motor.
- What must happen: Both transistors of a phase may never be on together, and each phase must get the right voltage. Switching off must really switch off.

<a name="targeted-six_pwm_motor"></a>
**6PWM driver, motor running**

- What is tested: The same driver with a motor: calibration, then turning both ways.
- What must happen: The library must find the true direction and position, and the motor must turn at the requested speed.

<a name="targeted-six_pwm_current"></a>
**6PWM driver, current sense**

- What is tested: The same driver with current sensors.
- What must happen: The library must find how the sensors are connected, and the motor must get the requested current.

<a name="targeted-stm32_six_pwm"></a>
**6PWM on STM32 timers**

- What is tested: The part of the library written for STM32 processors: which timers it chooses for the six pins.
- What must happen: The choice must be right for each set of pins, and the pins must then give the right signals.

### Calculations, without a motor

<a name="targeted-math"></a>
**Calculations**

- What is tested: The calculations that turn measured currents into torque, and the wanted torque into voltages; the controllers and filters.
- What must happen: Each result must match the exact formula, for normal, negative, very small and very large values.

<a name="targeted-extremes"></a>
**Extreme values and accuracy**

- What is tested: The basic functions with values that should never happen: huge, infinite or invalid numbers.
- What must happen: Nothing may hang, and a single bad value may not spoil the results that follow. The precision of the fast sine, cosine and similar functions is checked too.

<a name="targeted-integer_macros"></a>
**Macros with integers**

- What is tested: The small helpers for sign, limits and rounding, used with whole numbers.
- What must happen: They must compile and give the right result.

### Position sensors, without a motor

<a name="targeted-sensors"></a>
**Position and speed of the sensors**

- What is tested: Hall sensors, encoders and magnetic sensors with a known movement: slow, fast, back and forth, thousands of turns, shaking on the spot.
- What must happen: The position and speed worked out by the library must match the real movement.

<a name="targeted-read_i2c"></a>
**I2C sensor**

- What is tested: Three magnetic sensor chips read over I2C.
- What must happen: The angle read must be the true one, at rest and turning.

<a name="targeted-read_i2c_faults"></a>
**I2C sensor, faults**

- What is tested: A chip that does not answer, or a blocked bus.
- What must happen: The angle may not jump, and the error must be reported.

<a name="targeted-read_i2c_bus"></a>
**I2C bus check**

- What is tested: The function that checks the I2C bus and frees it.
- What must happen: It must free a blocked chip, and say so when it cannot.

<a name="targeted-read_analog"></a>
**Analog sensor**

- What is tested: A magnetic sensor that gives its angle as a voltage.
- What must happen: The angle read must be the true one, also with noise, and no turn may be miscounted.

<a name="targeted-read_pwm"></a>
**PWM sensor**

- What is tested: A magnetic sensor that gives its angle as pulses.
- What must happen: The angle and the speed must be the true ones.

<a name="targeted-read_pwm_faults"></a>
**PWM sensor, faults**

- What is tested: The same sensor with a missing pulse, or a pulse handled late.
- What must happen: The angle may not jump.

<a name="targeted-read_pwm_clock"></a>
**PWM sensor, clock overflow**

- What is tested: The same sensor while the clock of the board goes back to zero.
- What must happen: The angle and the speed must stay right.

<a name="end-to-end"></a>
## From start-up to the limits

One sketch plays the whole life of a motor, step by step, on about 1800 combinations of motor, sensor, driver and
settings. When a step fails, the next ones are not judged, because they would mostly show the consequences. The exact
combinations and limits are in [phased.md](phased.md).

### The steps

<a name="step-build"></a>
**Compiling**: the test sketch is compiled with the library. What must happen: it must compile.

<a name="step-sensor"></a>
**Start-up, position sensor**: the library finds the index mark of the encoder, then the direction and the position of the sensor. What must happen: they must be the true ones of the simulated motor.

<a name="step-current"></a>
**Start-up, current sensors**: the library finds how the current sensors are connected. What must happen: it must report no error.

<a name="step-charac"></a>
**Measuring the motor**: the library measures the resistance and inductance of the motor (optional step). What must happen: they must be close to the true values.

<a name="step-tune"></a>
**Tuning the current control**: the library computes the settings of its current control, then a current is requested with the rotor held. What must happen: the settings must match the textbook formula, and the current must reach its target.

<a name="step-torque"></a>
**Torque**: a torque in each direction, then none, with the rotor held. What must happen: the true current must reach each target.

<a name="step-velocity"></a>
**Speed**: a speed, the opposite one, a slow one, then a stop. What must happen: the motor must reach each speed in time and hold it.

<a name="step-angle"></a>
**Position**: a move forward, then the same one back. Without a sensor, also a move to a negative angle. What must happen: each move must have the right size.

<a name="step-ff"></a>
**Following a moving position**: the target position moves steadily (`feed_forward_velocity`). What must happen: the motor must follow at the same speed.

<a name="step-limits"></a>
**Limits**: the current limit is lowered while the motor speeds up, then the speed limit during a move. What must happen: the motor must obey the new limits.

<a name="step-fault"></a>
**Faults**: a late loop, a sudden load or an unplugged wire while turning (optional step). What must happen: the motor must not run away.

<a name="step-endurance"></a>
**Long run**: the motor turns for a long time in both directions (optional step). What must happen: the speed and the current must stay right.

### The sensors

<a name="sensor-hall"></a>
**`hall`**: three hall sensors, which give a rough position.

<a name="sensor-hall_smooth"></a>
**`hall_smooth`**: hall sensors with the `SmoothingSensor` of the drivers library, which fills in the position between two edges.

<a name="sensor-encoder"></a>
**`encoder`**: an encoder with an index mark.

<a name="sensor-magnetic"></a>
**`magnetic`**: a magnetic sensor read over SPI.

<a name="sensor-magnetic_i2c"></a>
**`magnetic_i2c`**: a magnetic sensor read over I2C.

<a name="sensor-magnetic_analog"></a>
**`magnetic_analog`**: a magnetic sensor that gives its angle as a voltage.

<a name="sensor-magnetic_pwm"></a>
**`magnetic_pwm`**: a magnetic sensor that gives its angle as pulses.

<a name="sensor-observer"></a>
**`observer`**: no sensor: the position is worked out from the currents (MXLEMMING observer).

<a name="sensor-openloop"></a>
**`openloop`**: no sensor: the motor follows a turning magnetic field.
