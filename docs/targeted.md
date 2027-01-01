# Targeted tests

`python3 suite/targeted.py` plays many **short independent cases**, each on **one calibration or one calculation** of
the library, in a few minutes on 4 cores. They complement the end-to-end scenarios (`run_tests.sh`, `suite/phased.py`):
a failure names the function and the wiring, not only its effect on the motion. Nothing else has to be run.

```
python3 suite/targeted.py                                  # simplefoc/Arduino-FOC@dev, every case
python3 suite/targeted.py --lib pull/123                   # another version, compared with dev
python3 suite/targeted.py --lib pull/123 --against none    # without the comparison, twice as fast
python3 suite/targeted.py --filter 'current_sense_3/*'     # some cases (several patterns: separated by commas)
python3 suite/targeted.py --filter 'math/*' -v             # every check, and what the library printed
python3 suite/targeted.py --list
```

On GitHub: *Simulation suite*, *Run workflow*, suite = `targeted`; the report is on the page of the run. There the tests are
[compiled as for a board](phased.md#compiled-as-for-a-board) (`--build stm32`) and run on an ARM machine; on a computer the default is
a normal build.
Exit code: 0 no unexpected failure, 1 at least one, 2 nothing could run (e.g. the library does not compile).
Report: `out/targeted/report.md`, one foldable part per family, open when a case fails: one row per case and one column
per step, or, for `math`, one row per function and one column per kind of value; each run is kept in `out/targeted/runs/<case>/`.
The column titles of the report are links to [the columns of the report](#the-columns-of-the-report), which says what each test does
and when it fails.

## What is in, what is not

The user gives pins to the library, and the library promises to find how they are really connected. The cases connect
the hardware in **every way the library says it corrects**. Not in: user mistakes and broken parts (unplugged hall
wire, short circuit...), which are in [tests/edge_cases.yaml](../tests/edge_cases.yaml).

| family | cases per motor | what varies |
|---|---|---|
| `current_sense_3` | 48 | three sensors: 6 orders x 8 signs |
| `current_sense_2` | 72 | two sensors: on any two legs, in any order (6), 4 signs, given to the library as phases A B, A C or B C |
| `current_sense_stepper` | 8 | both coils of a stepper: 2 orders x 4 signs |
| `current_sense_hybrid_3`, `current_sense_hybrid_2` | 48, 72 | stepper on a 3PWM driver (hybrid): same orders and signs as the two first families |
| `current_sense_noise` | 6 | zero offsets found with noisy readings |
| `motor_wires_magnetic` | 12 | 6 orders of the motor wires, magnetic sensor mounted either way round |
| `sensor_reversed` | 12 | magnetic sensors on I2C (AS5600, AS5048B), analog and PWM (interrupts, `pulseIn()`), and `GenericSensor`, mounted either way round |
| `linear_hall_motor` | 24 | `LinearHall` (Arduino-FOC-drivers) in front of the rotor or of a magnet on the shaft, sensors 60, 90 or 120° apart, motor wires straight or swapped |
| `calibrate_again` | 8 | the command `MFR` while the motor turns, with four sensors, motor wires straight or swapped |
| `leave_open_loop` | 6 | from the open loop to the position control (`MC2`), with three sensors, both ways |
| `generic_current_sense_motor` | 2 | `GenericCurrentSense`: the currents are read by a function of the user, two or three sensors |
| `motor_wires_hall` | 12 | 6 orders of the hall wires, motor wires straight or swapped |
| `encoder_index` | 10 | index position, encoder mounted either way round |
| `start_angle` | 24 | rotor angle at power-up, with a magnetic sensor, an encoder and halls |
| `six_pwm_driver` | 6 cases | `BLDCDriver6PWM` without a motor: duty of the six outputs, dead time, `PhaseState`, trapezoidal modulation, enable and disable; dead time made by the timer (hardware) or by the code (software) |
| `six_pwm_motor` | 8 | sensor alignment and a turning motor on a 6PWM driver: hardware and software dead time x 4 modulations |
| `six_pwm_current` | 2 | current sense alignment and current loop on a 6PWM driver, hardware and software dead time |
| `trapezoidal_alignment` | 2 | sensor alignment made with a trapezoidal modulation |
| `current_sense_low_side` | 9 | `LowsideCurrentSense`, three sensors, with the conversion times of an STM32F103: 3 orders x 3 signs |
| `low_side_window` | 3 groups | what the low-side sense reads at the highest voltages, with and without enough time to measure |
| `low_side_top_speed` | 4 | current control up to the top speed with a low-side sense, on a wheel and an outrunner of very low resistance, with and without enough time to measure |
| `low_side_enable` | 2 | first readings after `enable()`, 6PWM driver |
| `stm32_six_pwm` | 2 groups | the library's own STM32 timer code: which timers it takes for the six pins, and what the pins then do; no motor |
| `stm32_current_sense`, `stm32_current_sense_h743`, `stm32_current_sense_esc1`, `stm32_current_sense_six_pwm` | 89 cases | the library's own STM32 code for the low-side current sense on a simulated processor ([docs/stm32.md](stm32.md)): STM32F103, F446, F746, G431, H723, L476, B-G431B-ESC1, with and without `SIMPLEFOC_STM32_ADC_INTERRUPT`, seven sets of pins, and STM32H743; no motor |
| `stm32_analog_read_m0`, `stm32_sensors_m0` | 20 cases | the current sense with `analogRead()` and the position sensors on an STM32F072 (Cortex-M0) and an STM32G071 (Cortex-M0+); the library has no low-side sense for them, and must say so |
| `stm32_*_more`, `stm32_*_f411`, `stm32_*_g474`, `stm32_*_f303`, `stm32_*_f103c8` | 142 cases | a part of the tests above and below on an STM32F103C8 (Blue Pill), F405, F411, G474 and F303 ([stm32.md](stm32.md)) |
| `gd32_motor`, `gd32_stop`, `gd32_analog`, `gd32_sensors`, `gd32_bus` | 19 cases | a simulated GD32F130 with its Arduino core ([gd32.md](gd32.md)). `gd32_motor` and `gd32_stop` only with a version of the library that has GD32 code |
| `esp32_pwm`, `esp32_pwm_ledc`, `esp32_pwm_software`, `esp32_pwm_c3`, `esp32_pwm_c6` | 47 cases | the PWM pins of one to four motors on a simulated ESP32, ESP32-S3, ESP32-C3 and ESP32-C6, with the library's own code and the drivers of Espressif ([esp32.md](esp32.md)) |
| `esp32_current`, `esp32_current_software`, `esp32_current_ledc`, `esp32_current_c3`, `esp32_current_c6` | 43 cases | the in-line and low-side current senses on the same processors, one or two motors, next to other analog pins or an encoder |
| `avr_numbers`, `avr_clock`, `avr_motor`, `avr_halls`, `avr_current` | 31 cases | the program of an Arduino Uno or Mega in an emulator, with the simulated motor ([docs/chips.md](chips.md)) |
| `stm32_two_motors` | 96 cases | two drivers and two low-side current senses on one simulated STM32, then both motors in closed loop: six processors, with and without `SIMPLEFOC_STM32_ADC_INTERRUPT`, eight pairs of timers |
| `math` | 5 groups | Clarke (and the two coil currents of a hybrid stepper), Park, modulation, PID, low-pass filter; no motor |
| `math_no_fpu` | 5 groups | the same, compiled for a processor without FPU ([phased.md](phased.md#compiled-as-for-a-board)); on a computer, the same as `math` |
| `extremes` | 5 groups | functions of `foc_utils`, modulation, PID and filter with extreme values: 0, tiny, huge, infinite, NaN; accuracy of `_sin`, `_cos`, `_sincos`, `_atan2`, `_sqrt`; no motor |
| `observer` | 1 group | angle of the MXLEMMING observer (Arduino-FOC-drivers, the version pinned in `suite/run_suite.py`; `--drivers` for another one) from exact voltages and currents; no motor |
| `observer_motion` | 1 group | angle, position and speed of the same observer over a whole movement, three motors, up to 24 000 rpm; no motor simulated |
| `smoothing` | 2 groups | angle of the `SmoothingSensor` (Arduino-FOC-drivers) behind hall sensors and behind a sensor read once in 10 calls, from a known movement; no motor |
| `drivers_top_speed` | 12 | a motor driven to its top speed on the `SmoothingSensor` or on the observer: wheel, outrunner, drone motor, both ways |
| `integer_macros` | 1 | `_sign` and `_constrain` with integers, in a sketch of their own: if they refuse integers, only this case fails |
| `sensors` | 4 groups | position and speed computed by `HallSensor` (with and without interrupts), `Encoder` (with and without index) and `Sensor` (14 bit angle, as the magnetic sensors) from known pulses and angles; no motor |
| `read_i2c`, `read_i2c_faults`, `read_i2c_bus` | 8 | what `MagneticSensorI2C` reads from an AS5600, AS5048B, MT6701; a reading not answered, a bus held low, `checkBus()`; no motor |
| `linear_hall` | 9 | position and speed computed by `LinearHall`: sensors 60, 90 or 120° apart, 1, 7 or 15 pole pairs; no motor |
| `user_functions` | 3 groups | `StepDirListener` (steps and direction), `GenericSensor` and `GenericCurrentSense` (functions of the user); no motor |
| `driver_sensors` | 22 | the other angle sensors of Arduino-FOC-drivers: 20 drivers of chips, each against the chip of its datasheet (A1334, AEAT-8800, AS5047, AS5047U, AS5048A, AS5145, AS5600, KTH7812, MA330, MA730, MA735, MT6701, MT6816, MT6826S, MT6835, SC60228), `HysteresisSensor`, `HallSensorAny`; no motor |
| `gate_drivers` | 9 | the gate driver chips of Arduino-FOC-drivers: DRV8316, DRV832x, DRV8376, TMC6200 with 3 and 6 PWM inputs, against the registers of their datasheets; `SimpleFOCNanoDriver`; no motor |
| `driver_comms` | 5 | every register through `PacketCommander` in text and in binary and through I2C, the three telemetries, the settings kept in an I2C memory (Arduino-FOC-drivers); no motor |
| `driver_utilities` | 3 | `PreciseAngle`, `TrapezoidalPlanner`, `GenericVoltageSense` (Arduino-FOC-drivers); no motor |
| `utility_examples` | 42 cases | the 39 sketches of `examples/utils`, compiled as they are, each with what it needs around it (`tests/utility_examples.yaml`) |
| `read_analog` | 3 | what `MagneticSensorAnalog` reads: whole range, part of the range, noise; no motor |
| `read_pwm`, `read_pwm_faults`, `read_pwm_clock` | 7 | what `MagneticSensorPWM` reads with interrupts and with `pulseIn()`, 920 and 115 Hz; a missing pulse, a late interrupt, overflow of the clock; no motor |

Not covered yet: the ADC and PWM code of processors other than STM32, GD32F130, ESP32 and the Arduino Uno and Mega. In Arduino-FOC-drivers: the CAN bus, the
TLE5012B, the low power encoder, the CORDIC, the settings in the flash of a processor, the STSPIN32G4, the encoder of the ESP32, and everything for the RP2040 and the SAMD.

## How a case is judged

Against the **true state of the simulated motor**, never against a stored run, so there is no reference to
regenerate. **The run stops at the first wrong check**: what follows would only measure the consequences.

- *Current sense*: the sensor alignment is skipped (true values given), so that only the current sense is tested. The
  three amplifiers have different zeros. After `init()` and after the alignment every measured phase must read 0 at rest; then a voltage
  is put on each leg in turn, and every measured phase must read its own true current, with its sign; then, rotor
  held, the true torque current must follow a target of each sign.
- *Sensor alignment*: direction, then the electrical angle the library computes with the zero it found against the
  true one, at rest and turning both ways (0.15 rad; hall sensors: half a sector more), and the true speed.
- *6PWM driver*: against the state of the six simulated transistors over a PWM period: never both of a leg on, mean voltage
  equal to the duty, dead time between half of `dead_zone` and `dead_zone` at each edge (the library's code for STM32 gives
  the full `dead_zone` with the timer and half of it in software). A floating phase carries no current except through the
  diodes.
- *STM32 timers*: the files of `src/drivers/hardware_specific/stm32` are compiled as they are, on simulated registers
  ([sim/stm32/stm32_def.h](../sim/stm32/stm32_def.h)): STM32F103 timers, with the pins of the STM32F103RC and of the
  B-G431B-ESC1. The state of each pin over a period is worked out from the registers as the reference manual describes them.
  Twelve sets of pins must give hardware 6PWM, software 6PWM or a refusal; then, for the accepted ones, duty, dead time and
  phase states. A memory error in the driver init is a failed check of that set of pins. A library version that calls
  another HAL function does not compile until that function is added to the file. Not simulated: synchronisation
  between timers (only the registers that ask for it are checked), and the other STM32 families.
- *Current sense on STM32*: a sketch as a user writes it, the library's STM32 files, the drivers of ST and the STM32 Arduino core as
  they are, on simulated timers, ADC, DMA and interrupts ([docs/stm32.md](stm32.md)). The currents are given: an amplifier gives the
  current of its phase only while the low side of this phase conducts. Every check runs, even after a wrong one. A sample taken with
  the low side off, too old, or stored under another phase gives a current that is clearly wrong.
- *Math*: against the textbook formula in double precision, on a grid that holds every sector limit, 0 and 2 pi, and
  a point on each side of them. All the checks of a group run.

- *Extreme values*: **fails** when an input that has a right answer gets a wrong one, when a number does not fit in the
  integer it is converted to (the result then depends on the processor: the PC may be right and the board wrong), on a
  read outside a table, and when one bad input stays in a controller (its output is still not a number after 2000 normal
  ones). What comes out for an input without a right answer (NaN, infinity), or for one call only, is listed under
  *Noted* in the report and is not a failure. For these cases the library is compiled with run-time checks of the tables
  and conversions (`arch: checked`).

- *Accuracy* (column of the same table, group `accuracy`): the approximations against the true functions in double precision,
  over the whole range they are used in. The column shows the largest error, of dev and of the tested version when they
  differ; the mean error and the input of the largest one are under the table. Speed is not measured.

  | function | inputs | on dev: largest, mean | limits |
  |---|---|---|---|
  | `_sin`, `_cos`, `_sincos` | one turn, 1 048 577 angles (16 per step of 1/65536 turn that the function uses) | 0.016 %, 0.005 % (100 % = 1) | 0.018 %, 0.0055 % |
  | `_atan2` | 1 048 576 directions, vectors of length 0.001, 1 and 1000 | 0.0117°, 0.0037° | 0.0125°, 0.0042° |
  | `_sqrt` | 1e-6 to 1e6, 1 000 000 values, 50 000 per power of 4 (the error repeats itself) | 3.44 %, 2.3 % (relative) | 3.5 %, 2.4 % |

  The limits are just above the errors of the methods themselves. Sine: rounding of the angle (0.0096 %), straight line
  between two values of the table (0.0075 %), rounding to 1/32768 (up to 0.0046 %); not all at the same angle, 0.017 % at most.
  `_atan2`: error of the polynomial. `_sqrt`: error of the constant without a correction step. A version that is less
  accurate but within the limits passes, and the two numbers show it. A new method with other errors needs new limits.

- *Sensors*: a described shaft moves step by step at an exact speed; its pulses reach the interrupt functions at their
  exact time and `update()` / `getVelocity()` are called as `loop()` does. Situations: usual, slow, standstill (also for
  two hours), reversal, vibration on the limit between two positions, zero crossing, overflow of `micros()` while moving
  and at standstill, fast and slow loop, high speed, 6000 turns each way, index (first pass, pulses lost, reversal),
  one failed reading, one invalid hall state, one missed hall interrupt, the six hall positions at power-up. **Fails** when the position is not the one of the shaft, or when the speed
  is wrong once the sensor has received what it needs. Not judged, because no sensor can know it: the speed just after a
  start or a reversal, or between two pulses while the shaft slows down. Limits of the classes, not tested: more than
  0.2 turn between two calls (angle sensors), a loop slower than the hall steps without interrupts, vibration with an encoder read
  on one edge only (`Quadrature::OFF` counts it as movement), 2^31 encoder counts. These cases are compiled for 32 bits
  (`arch: "32"`, package `g++-multilib`): `long` and the clock overflow as on the boards.

- *Reading of a magnetic sensor* ([sketches/targeted_reading](../sketches/targeted_reading/targeted_reading.ino)): the
  magnet is moved by the test, the chip answers on the simulated bus or pins ([simulated-hardware.md](simulated-hardware.md)).
  **Fails** when the angle is not one the magnet had since the oldest instant the sensor can know (PWM: two periods), when
  the number of turns or the speed is wrong, or when one lost reading moves the angle. The time of one reading is under
  *Noted*. Limits, not judged: the delay itself, and with PWM a speed up to 1.4 times too high for one reading (pulse in whole us).

- *Monitoring and commands* ([sketches/targeted_control](../sketches/targeted_control/targeted_control.ino)): the test holds
  the other end of the serial port. Every choice of the seven variables of `monitor()` with two sets of separators, and one
  line every `monitor_downsample` calls. Two motors with the same readings, one of them monitored: the voltage must be the
  same. `Commander`: `T<target> <limit> <limit>` in the six motion modes, with a voltage and with a current limit; list of the
  commands, decimals, echo, machine readable and silent modes; a line longer than `MAX_COMMAND_LENGTH` changes nothing and
  the next one is read; a negative limit, or one that is not a number, must not be taken. The other parameters of the Commander are in the scenario `commander_params`.

- *Feed-forward of the torque control* (same sketch): the readings do not change and the gains are proportional, so the voltage
  is known exactly. `feed_forward_voltage` and `feed_forward_current` in the four torque modes, with one and with ten
  `loopFOC()` for each `move()`: the voltage must be the same. In open loop, `shaft_angle` and `shaft_velocity` must be those of
  the speed asked for, in both directions.

- *Stop, restart and limit of the torque* (same sketch): after `disable()` the driver must be cut and no voltage written;
  after `enable()` it must be on, and the velocity and current controllers give 0 for an error of 0 (nothing left of the
  integral of before), BLDC and stepper. A torque target above `current_limit` (`voltage_limit` in voltage mode) must be
  limited in the four torque modes, in both directions.

One ADC step of noise is put on the current readings, as on any real board: with none, a measured phase reads exactly
0 at times, which the library takes for a phase that is not measured. That defect has its own check in `math/clarke`.

## The columns of the report

A click on a column title of the report opens its row here, and a mouse over the title shows the second cell. An empty
cell in the report: that case does not make this check. Each family that has its own columns has its own table below,
because the same word can hold different values (a *large* current, a *large* angle). The sketches with the exact values are
in [sketches/](../sketches) (`targeted*`).

<a name="case"></a>
### What describes the case

The first columns of the families that play one calibration on many wirings.

| column | what it is |
|---|---|
| <a name="case-motor"></a>motor | simulated motors that gave this result ([tests/targeted.yaml](../tests/targeted.yaml)): gimbal (small currents), hub (hoverboard wheel), drone (very low resistance), stepper, hybrid (stepper on a 3PWM driver) |
| <a name="case-legs-measured"></a>legs measured | leg really measured by each current sense pin, in the order the pins are given to the library: `BCA` means that the pin given as phase A measures leg B |
| <a name="case-signs"></a>signs | amplifier of each pin wired straight (`+`) or the other way round (`-`) |
| <a name="case-given-as"></a>given as | with two sensors: the two phases of the library that are given a pin, the third one is `_NC` |
| <a name="case-noise-a"></a>noise [A] | standard deviation of the noise on each current reading |
| <a name="case-seed"></a>seed | number of the random draw of the noise: same settings, other noise |
| <a name="case-dead-time"></a>dead_time | 6PWM: dead time made by the timer (hardware) or by the code of the library (software) |
| <a name="case-wires"></a>wires | motor phase connected to each leg of the driver: `ACB` means that B and C are swapped |
| <a name="case-halls"></a>halls | hall sensor connected to each of the three pins given to `HallSensor` |
| <a name="case-reversed"></a>reversed | 1: sensor mounted the other way round, its angle decreases when the motor turns forward |
| <a name="case-index-at-turn"></a>index at [turn] | place of the encoder index on the turn |
| <a name="case-rotor-at-deg"></a>rotor at [deg] | electrical angle of the rotor at power-up |
| <a name="case-gd32-use"></a>gd32_use | what the program uses on the GD32F130: the outputs of a 6PWM driver, the low-side current sense, the same with `analogRead()` of another pin, an analog sensor, the in-line current sense, a 3PWM driver, the emergency stop pin |
| <a name="case-processor"></a>processor | STM32 simulated with its own code: `f103`, `f446`, `f746`, `g431`, `h723`, `h743`, `l476`, `f072`, `g071`, `f103c8`, `f405`, `f411`, `g474`, `f303`, `gd32f130` ([gd32.md](gd32.md); `_stop`: with its emergency stop pin), or the B-G431B-ESC1 (`esc1`); `_irq`: built with the flag `SIMPLEFOC_STM32_ADC_INTERRUPT`. `uno`, `mega`: Arduino Uno and Mega ([chips.md](chips.md)), `uno_inline` the Uno with the current sense. `esp32`, `esp32s3`, `esp32_ledc`, `esp32_softdt`: ESP32 ([esp32.md](esp32.md)) |
| <a name="case-esp32-pwm"></a>esp32_pwm | motors that the program starts one after the other, by their number of PWM outputs. 25 kHz; `two_3PWM_two_frequencies`: 25 and 20 kHz |
| <a name="case-esp32-current"></a>esp32_current | current senses that the program starts: in-line or low-side, one or two motors, frequency of the PWM (25 kHz otherwise); `and_pin`, `and_pin_adc2`: another pin read with `analogRead()`, on the ADC of the currents or on the other one; `and_sensor`: a `MagneticSensorAnalog`; `and_encoder`: an encoder; `inline_adc2`: ESP32-C3, phase C on GPIO5, a pin of its second ADC |
| <a name="case-magnet"></a>magnet | what the two linear hall sensors see: `rotor` the magnets of the motor (waves of 180 and 220 counts, 10 bit ADC), `shaft` one magnet on the shaft (1440 and 1760 counts, 12 bit ADC) |
| <a name="case-sensors-apart-deg"></a>sensors apart [deg] | distance between the two linear hall sensors, in electrical degrees |
| <a name="case-way"></a>way | 1: the motor turns forward, -1: backward |
| <a name="case-pins-and-timer"></a>pins and timer | timer of the PWM pins given to the driver, three sensors on usual pins. `two_sensors`: TIM1, phases B and C only. `channel_0`: TIM1, a sensor on a pin that is channel 0 of the ADC. `two_motors`: on TIM1 and TIM4. `read_first`: TIM1, another pin of the same ADC is read before `current_sense.init()` |
| <a name="case-timers-of-the-two-motors"></a>timers of the two motors | timer of the PWM pins of motor 1, then of motor 2. `TIM8_TIM1`, `TIM4_TIM1`, `TIM1_TIM8_6PWM`: both drivers start before the two current senses; the others: one motor after the other. `TIM1_PC6`: PC6, PC7 and PC8 (PB4, PB5 and PB0 on the STM32G431) for motor 2, the library chooses the timer, TIM3 or TIM8; in the cases with TIM8 the program keeps TIM3 for itself (`stm32_reserveTimer()`). `TIM1_TIM3+4`: motor 2 on two timers |
| <a name="case-sensor"></a>sensor | position sensor used |
| <a name="case-what-is-read"></a>what is read | readings made with the ADC: `inline` the in-line current sense, `inline_two_motors` the one of two motors, `low_side_and_...` a low-side current sense with a pin, an analog magnetic sensor or the in-line current sense of another motor, `inline_and_regular` the in-line current sense with `_readRegularADCVoltage()` |
| <a name="case-signal"></a>signal | PWM signal of the sensor: `1_kHz`, `200_Hz`, `short_pulse`, a pulse a little shorter than the one of the angle 0, or `speed_and_direction`, 200 Hz read by `STM32SpeedDirInput` |
| <a name="case-what-the-port-does"></a>what the port does | text on the serial port: `sending`, `receiving`, `100_commands_per_s`, commands without a pause (`no_pause` with the default answers and `\r\n`, `no_pause_LF` with `\n`, `no_pause_no_answer`), or `monitor` |
| <a name="case-what-stops-the-outputs"></a>what stops the outputs | emergency stop of the timer: `pin` its input BKIN, set after `driver.init()`, `pin_before_init` set before, `comparator_A` to `comparator_C` the comparator on the shunt of that phase |
| <a name="case-example"></a>example | sketch of `examples/utils`, with what is connected to it: [tests/utility_examples.yaml](../tests/utility_examples.yaml) |
| <a name="case-what-the-program-does"></a>what the program does | with the watchdog: `loop` the loop of a motor goes on, `loop_stops` the program stops |
| <a name="case-what-the-program-uses"></a>what the program uses | Arduino Uno and Mega: `clock` the time only, `clock_restarts` when the 32 bits of `micros()` are full, `voltage` and `angle` with an encoder, `open_loop`, `halls`, `current` the in-line current sense; `_timer0`: PWM on the timer of `micros()` |
| <a name="case-modulation"></a>modulation | modulation chosen after the alignment, for the speed control |
| <a name="case-modulation-align"></a>modulation_align | modulation used during the alignment |

<a name="current"></a>
### Current sense alignment

Families `current_sense_3`, `current_sense_2`, `generic_current_sense_motor`, `current_sense_stepper`, `current_sense_hybrid_3`, `current_sense_hybrid_2`,
`current_sense_noise`, `six_pwm_current`, `current_sense_low_side`. The library must find which leg each pin measures, and its sign. The sensor alignment is
skipped (true values given). The steps are played from left to right and stop at the first wrong one. Everything is
compared with the true currents of the simulated motor at the instant of each reading (low side: when the ADC sampled). *Zero limit* below: one ADC step
(2.4 mA gimbal and steppers, 12 mA hub) plus four standard deviations of the noise left after averaging.

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="current-start-up"></a>start-up | `init()` of the current sense, then `initFOC()`, which runs the current sense alignment | both must return a success | one returns 0, or never returns |
| <a name="current-zero"></a>zero | mean of 200 readings with 0 V on the motor, after `init()` and again after the alignment; each amplifier has its own offset | the true current, 0 A | a measured phase is off by more than the zero limit |
| <a name="current-phase-a"></a>phase A | a voltage on leg A, then B, then C (two coils: A then B): what the library reads for phase A, mean of 200 readings | the true current of phase A, with its sign | the error is above the zero limit + 2 % of the usual test current (0.4 A gimbal, 5 A hub, 1.4 A steppers). A wrong order or sign is far beyond |
| <a name="current-phase-b"></a>phase B | the same three voltages: what the library reads for phase B | the true current of phase B, with its sign | same limit |
| <a name="current-phase-c"></a>phase C | the same three voltages: what the library reads for phase C | the true current of phase C, with its sign | same limit |
| <a name="current-torque-current"></a>torque current | current control (`foc_current`) with the rotor held, a positive target then a negative one (0.3 A gimbal, 2 A hub, 0.5 A steppers), mean over 50 ms once settled | the target for the true q current, 0 for the true d current, and the true d and q for the ones the library reads | one of them is off by more than the zero limit + 10 % of the target |

A phase without a sensor has an empty cell.

<a name="position"></a>
### Sensor alignment

Families `motor_wires_magnetic`, `sensor_reversed`, `motor_wires_hall`, `encoder_index`, `start_angle`, `six_pwm_motor`,
`trapezoidal_alignment`. The library must find the direction of the sensor and the zero of the electrical angle. The steps are played
from left to right and stop at the first wrong one. *Angle limit* below: 0.15 rad electrical (8.6°); with hall sensors, which only
give the sector, half a sector more: 0.67 rad (38.6°).

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="position-start-up"></a>start-up | `initFOC()`: index search if there is an index, then direction and zero of the sensor | it must return a success | it returns 0, or never returns |
| <a name="position-direction"></a>direction | the direction found (`sensor_direction`) | the true one, known from the wiring of the case | it is the other one, or unknown |
| <a name="position-angle-at-rest"></a>angle at rest | the electrical angle the library computes with the zero it found, motor stopped | the true electrical angle of the simulated rotor | the difference is above the angle limit |
| <a name="position-angle-turning"></a>angle turning | the same while the speed control turns the motor (10 rad/s gimbal, 4 hub, 50 drone; 4 for `sensor_reversed`), forward then backward: mean difference over 0.5 s, after 1 s | the true electrical angle at the same instants | the mean difference is above the angle limit |
| <a name="position-speed"></a>speed | during the same runs, the mean speed of the motor | the speed target | the true speed is more than 10 % away from the target |

<a name="linear_hall_motor"></a>
### Linear halls, sensor alignment (`linear_hall_motor`)

`LinearHall::init(&motor)` turns the motor by one turn of the ring to find the two waves, then `initFOC()` as above. The two amplifiers
have different zeros and different gains, and noise.

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="linear_hall_motor-centres"></a>centres | `init(&motor)`: the middle of the two waves | the true ones | one is off by more than 2 ADC counts plus 4 times the noise |
| <a name="linear_hall_motor-size-of-the-waves"></a>size of the waves | the ratio of the sizes of the two waves | the true ratio | it is off by more than 0.03 |
| <a name="linear_hall_motor-start-up"></a>start-up | `initFOC()` | it must return a success | it returns 0, or never returns |
| <a name="linear_hall_motor-direction"></a>direction | the direction found | the true one | it is the other one, or unknown |
| <a name="linear_hall_motor-angle-at-rest"></a>angle at rest | the electrical angle, motor stopped | the true one | the difference is above 0.15 rad |
| <a name="linear_hall_motor-angle-turning"></a>angle turning | the same while the motor turns, both ways | the true one | the mean difference is above 0.15 rad |
| <a name="linear_hall_motor-speed"></a>speed | the mean speed of the motor, both ways | the speed target | it is more than 10 % away |

<a name="calibrate_again"></a>
### Calibration again (`calibrate_again`)

The motor is calibrated and turns, then the zero of the angle is moved by 1 rad, as if the sensor had slipped on its shaft, and the command
`MFR` calibrates again. A jolt after it does not stop the case.

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="calibrate_again-first-calibration"></a>first calibration | every step of the [sensor alignment](#position) | as there | as there |
| <a name="calibrate_again-second-calibration"></a>second calibration | `MFR` while the motor turns | the motor must be ready | it is not |
| <a name="calibrate_again-stands-still"></a>stands still | the 0.5 s after the command, which sets the target to 0 | a motor that does not move | its speed goes above 10 % of the speed it had. Switched off and on (`ME0`, `ME1`), the same motor stays below 2 % |
| <a name="calibrate_again-direction"></a>direction | the direction found the second time | the true one | it is the other one, or unknown |
| <a name="calibrate_again-angle-at-rest"></a>angle at rest | the electrical angle with the second zero, motor stopped | the true one | the difference is above the angle limit |
| <a name="calibrate_again-angle-turning"></a>angle turning | the same while the motor turns, both ways | the true one | the mean difference is above the angle limit |
| <a name="calibrate_again-speed"></a>speed | the mean speed of the motor, both ways | the speed target | it is more than 10 % away |

<a name="leave_open_loop"></a>
### From the open loop to the position control (`leave_open_loop`)

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="leave_open_loop-calibration"></a>calibration | every step of the [sensor alignment](#position) | as there | as there |
| <a name="leave_open_loop-stays-in-place"></a>stays in place | 3 s in `velocity_openloop`, then `MC2` (position control), without a new target | the place where the motor was | it has moved by more than 0.5 rad in 2 s |

<a name="six_pwm_driver"></a>
### 6PWM driver outputs (`six_pwm_driver`)

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="six_pwm_driver-usual"></a>usual | every check of the case, one case per row. `outputs`: enable, disable, four sets of duties, voltage limit, dead time. `phase_states`: one phase off, high side only, low side only, then on again. `trapezoidal`: one electrical turn in steps of 5° | what the six simulated MOSFETs do over a PWM period: share of the time each one is on, dead time, current in a phase that is off | a share is off by more than 0.01 % of the period, a dead time by more than 1 ns, a phase that is off carries more than 10 mA, the wrong phase floats, or the direction of the voltage is off by more than 30° (`Trapezoid_150`: not between 0 and 30° ahead) |

<a name="low_side_window"></a>
### Low-side current sense, time to measure (`low_side_window`)

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="low_side_window-usual"></a>usual | rotor held, a voltage vector makes one electrical turn in steps of 5°, SinePWM and SpaceVectorPWM. `limit`: `driver.voltage_limit` leaves the low sides on until the last conversion, 30, 57 and 100 % of it asked. `pulled_to_0`: no such limit, `modulation_centered = 0`, highest duty cycle just low enough. `no_margin`, and the same voltage centered: too little time, not judged, the error is under *Noted* | the true current of each phase when the ADC sampled it ([times](faults.md#low-side)) | a reading is off by more than one ADC step, 5 standard deviations of the noise and 1 % of the largest current |

<a name="low_side_top_speed"></a>
### Low-side current sense, top speed (`low_side_top_speed`)

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="low_side_top_speed-usual"></a>usual | `foc_current` with a constant target from standstill to the top speed, then the other way through 0. `wheel`: hoverboard wheel, 2 A. `outrunner`: 5065 size motor of 30 mΩ, 20 A, estimated values. `motor.voltage_limit` is `driver.voltage_limit` / √3. `top_speed`: `driver.voltage_limit` leaves enough time to measure. `top_speed_no_margin`: it is the supply, the two errors are not judged and are under *Noted* | the target; the true current of each phase when the ADC sampled it ([times](faults.md#low-side)) | the true current exceeds 1.6 times the target (the voltage limit alone, with right readings, gives up to 1.5 times), a reading is off by more than 10 % of the target, the mean current at low speed is off by more than 10 %, the current takes more than 10 ms to follow a target that changes sign at the top speed, or the voltage limit was never reached |

<a name="low_side_enable"></a>
### Low-side current sense, enable (`low_side_enable`)

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="low_side_enable-usual"></a>usual | target 0 A with `foc_current`, 2 sensors, 6PWM driver: 20 times `disable()` then `enable()`, at different instants of the PWM period. The first reading was made while the low sides were off | no current flows, so no voltage is needed | with shunts (0 A when off): a voltage above 5 % of the limit. On a board that measures the voltage of the MOSFETs (`ls_off` -2 A): not judged, the voltage is under *Noted* |

<a name="stm32_six_pwm"></a>
### 6PWM on STM32 timers (`stm32_six_pwm`)

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="stm32_six_pwm-usual"></a>usual | every check of the case, one case per row. `timer_choice`: twelve sets of six pins, then a second motor. `timer_outputs`: for the accepted sets, five sets of duties, one phase off, high or low side only | the right answer for these pins (hardware 6PWM, software 6PWM or refused), then the state of the six pins worked out from the timer registers over a whole period | a set is accepted or refused by mistake, or gets the wrong timer outputs; a timer does not run at the frequency asked (0.2 %); both sides of a leg are on; the mean voltage is off by more than 0.2 % of the supply; the dead time is not between half of `dead_zone` and `dead_zone` (3 % margin) |

<a name="stm32_adc"></a>
### Low-side current sense on STM32 (`stm32_current_sense`, `stm32_current_sense_h743`, `stm32_current_sense_esc1`, `stm32_current_sense_six_pwm`)

25 kHz PWM, currents up to 20 A, three amplifiers with their zero in the middle of the range. One step of the ADC is 0.8 mV. On the
B-G431B-ESC1 the amplifiers are those of the processor, as the library sets them, behind the shunts and the resistors of the board:
9.1 V per volt of the shunt, 2.06 V without current ([docs/stm32.md](stm32.md)).
`stm32_current_sense_six_pwm`: six outputs of TIM1 and TIM8, neither of which can start the ADC. Only the column start is checked: the current sense must refuse.

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="stm32_adc-start"></a>start | `driver.init()`, `linkDriver()`, `current_sense.init()` | the reference manual: the trigger output of TIM3, the signal that the library uses, cannot start these conversions on an STM32F1, F4 or F7, everything else must work | a set of pins is accepted or refused by mistake, or the program stops for ever |
| <a name="stm32_adc-clock"></a>clock | the clock of the ADC that the library has set, at the full speed of the processor; not on the STM32F103 (its clocks come from the board files) nor for sensors on ADC3 | the datasheets: 36 MHz (F4, F7), 50 MHz (H7), 60 MHz (G4), 80 MHz (L4) | above the limit |
| <a name="stm32_adc-zero"></a>zero | the zeros found by the calibration of the library | the voltage of the amplifiers without current, as the ADC gives it | off by more than 0.4 step of the ADC |
| <a name="stm32_adc-currents"></a>currents | four sets of currents and duty cycles, each phase read by `getPhaseCurrents()` at five instants | the current given to this phase | off by more than 2.5 steps |
| <a name="stm32_adc-duty-changes"></a>duty changes | 1000 readings while the duty cycles are written at every instant of the PWM period, as a real program does; made last | the same | one of them is off by more than 2.5 steps |
| <a name="stm32_adc-instant"></a>instant | instant of the first conversion of each period, 20 periods | the middle of the time when the low side conducts | not one conversion with the low side on per period, or more than 0.3 us from the middle (plus half of the dead time) |
| <a name="stm32_adc-age"></a>age | the currents change at 12 instants of the PWM period | the time until all are read right | more than 1.2 PWM period |
| <a name="stm32_adc-other-pins"></a>other pins | one, then two other pins (temperature, battery) read 300 times in between, at every instant of the period; then the currents again | the voltage of these pins, the currents | a reading is off by more than 3 steps, a current by more than 2.5 |

<a name="stm32_analog"></a>
### analogRead() on STM32 (`stm32_analog_read`, `stm32_analog_read_m0`)

The in-line current sense of the library reads its pins with `analogRead()`. The one of the STM32 Arduino core runs here, on the simulated ADC
([docs/stm32.md](stm32.md)). Same currents and amplifiers as above; one step of 10 bits is 3.2 mV. One case per processor and per use of the ADC:
`inline`, `inline_two_motors`, `low_side_and_pin` (a battery voltage read with `analogRead()`), `low_side_and_sensor`
(`MagneticSensorAnalog`), `low_side_and_inline` (one motor each), `inline_and_regular` (another pin read with `_readRegularADCVoltage()`).

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="stm32_analog-start"></a>start | `driver.init()`, `current_sense.init()` of each motor | both must work | one of them fails, or the program stops for ever |
| <a name="stm32_analog-zero"></a>zero | the zeros found by the calibration of the library, in-line only | the voltage of the amplifiers without current | off by 1.5 steps of 10 bits or more |
| <a name="stm32_analog-currents"></a>currents | four sets of currents, each phase read five times by `getPhaseCurrents()` | the current given to this phase | off by more than 2.5 steps of 10 bits |
| <a name="stm32_analog-currents-with-analogread"></a>currents with analogRead | the same with another pin read in between; low-side sense: after one `analogRead()` of another pin, with a `MagneticSensorAnalog` read in between, or with the in-line sense of another motor | the same | the same |
| <a name="stm32_analog-12-bits"></a>12 bits | in-line sense: the same after `analogReadResolution(12)` | the same | the same |
| <a name="stm32_analog-other-pin"></a>other pin | the other pin or the angle of the sensor, read between the currents | its voltage, the angle | off by more than 2 steps, or 0.02 rad |

The report of the in-line cases also gives the time that one reading of the three phases takes, and the time between the first and the last phase. They
follow from an estimate of the waiting loops of ST (11 cycles per turn), not from a measurement on a board.

<a name="stm32_sensors"></a>
### Position sensors with interrupts on STM32 (`stm32_sensors`, `stm32_sensors_m0`)

The sensors of the library run with the real `attachInterrupt()`, `digitalRead()`, `pulseIn()` and `micros()` of the STM32 Arduino core, and
`STM32HWEncoder` of the drivers library with a simulated timer ([docs/stm32.md](stm32.md)). The signals change at exact instants. One case per
processor and per sensor: `encoder` (4096 counts per turn), `encoder_index`, `encoder_and_low_side` (with a low-side current sense read by
interrupts, which take precedence), `hall` (15 pole pairs), `pwm_pulse_in`, `pwm_interrupts` (1 kHz), `hw_encoder`, `hw_encoder_80000`
(80000 counts per turn on a timer that counts to 65535), `hw_encoder_set_angle` (`setCurrentAngle()` four times, at rest).

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="stm32_sensors-start"></a>start | `init()` of the driver, of the current sense and of `STM32HWEncoder` | all must work | one of them fails |
| <a name="stm32_sensors-speed"></a>speed | both directions, 300 to 1000000 signals per second, `update()` and `getVelocity()` each millisecond | the speed of the signals | off by more than 2 %; more than 0.1 rad/s at rest, after `setCurrentAngle()` |
| <a name="stm32_sensors-position"></a>position | the angle at the end; for the PWM sensors, five lengths of pulse | the number of signals given, the length of the pulse | off by more than 1 % of a count, or 0.5 % of a turn (PWM) |
| <a name="stm32_sensors-index"></a>index | the index comes once per turn, the program starts 100 counts after it | `needsSearch()`, then the angle counted from the index | the index is not seen, or the angle is off |

<a name="stm32_pwm_input"></a>
### PWM sensors measured by a timer of an STM32 (`stm32_pwm_input`)

`STM32PWMInput` and `STM32MagneticSensorPWM` of the drivers library: a timer measures the pulses alone. Signals of 1 kHz, of 200 Hz (the frequency
is given to the constructor), and pulses 0.5 us shorter than the one of the angle 0.

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="stm32_pwm_input-duty-cycle"></a>duty cycle | `STM32PWMInput` reads pulses of 40 % of the period | the signal | off by more than 0.5 %; at 200 Hz, also a period off by more than 1 % |
| <a name="stm32_pwm_input-position"></a>position | `STM32MagneticSensorPWM`, five angles | the length of the pulses | off by more than 0.5 % of a turn |
| <a name="stm32_pwm_input-short-pulse"></a>short pulse | the same, pulse a little shorter than `min_ticks` | the angle 0 | off by more than 0.03 rad |
| <a name="stm32_pwm_input-speed-and-direction"></a>speed and direction | `STM32SpeedDirInput`, pulses of 50 % at 200 Hz | half of the range of speed | off by more than 0.5 rad/s, or a timer that overflows before the end of the period |

<a name="stm32_serial"></a>
### Serial port of an STM32 (`stm32_serial`)

`Commander` and `monitor()` run with the real `HardwareSerial` of the STM32 Arduino core, on a simulated serial port at 115200 bauds
([docs/stm32.md](stm32.md)). Each byte takes 87 us on the wire, and the core keeps 63 of them at most in each direction: writing more stops the program. The motor is a
stand-in, a wait of 205 us at each loop (measured on a GD32F103 at 64 MHz). Cases: `sending`, `receiving`, `100_commands_per_s`, commands `no_pause`
(`T0.800`, lines that end with `\r\n`), `no_pause_LF` (`T1`, with `\n`), `no_pause_no_answer` (`VerboseMode::nothing`), and `monitor` (7 values every 10 loops).

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="stm32_serial-bytes"></a>bytes | sends and receives texts | the same texts at the other end | a byte is lost or wrong |
| <a name="stm32_serial-time"></a>time | writes 1 to 190 bytes, from ten places in the buffer of the core | the times measured on a GD32F103 with a later version of the core | the measured time is out of the range found, by more than 0.1 ms; the speed is off by 2 % |
| <a name="stm32_serial-loop"></a>loop | loop of the motor with `command.run()` or `monitor()`, commands coming for 0.5 s | the longest loop | over 1 ms at 100 commands per second, over 20 ms without pause |
| <a name="stm32_serial-commands"></a>commands | the same | the number of commands sent | one is lost, at 100 per second or without answers |

The longest loop with `monitor()` is written in the report and is not a failure: the library says that monitoring slows the program down.

<a name="stm32_break"></a>
### Emergency stop of an STM32 (`stm32_break`, `stm32_comparator`)

The timer of the motor has an input that switches its outputs off without the program (break). The library does not use it: the test sets it with the drivers of ST, next to
`BLDCDriver6PWM` on TIM1, and checks that the library leaves it alone. `pin`: the pin BKIN (PB12), set after `driver.init()`; `pin_before_init`: before;
`comparator_A` to `_C` (STM32G431): a comparator of the processor on the shunt of a phase, against a limit set with the DAC3.

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="stm32_break-start"></a>start | `driver.init()`, `enable()`, `setPwm()` | the six pins | no output switches |
| <a name="stm32_break-stop"></a>stop | the input goes up, or the current of the phase goes over the limit, while the program does nothing | the instant of the cause | an output is still on 2 us later, or the flag of the timer is not set |
| <a name="stm32_break-stays-off"></a>stays off | `setPwm()` again, `disable()` then `enable()`, outputs allowed again (`MOE`) while the cause is still there, then the cause goes away | outputs off | one of them switches |
| <a name="stm32_break-again"></a>again | the cause is gone, the program sets `MOE` | outputs that switch | none does |

After such a stop, only the program can start the outputs again: `driver.enable()` does not, and the library gives no sign that they are off.

<a name="gd32_motor"></a>

### GD32F130: `gd32_motor`, `gd32_analog`

PWM, currents and other analog pins of a simulated GD32F130 ([gd32.md](gd32.md)). `gd32_sensors`, `gd32_bus` and `gd32_stop` have the columns of the same tests on STM32.

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="gd32_motor-start"></a>start | `driver.init()`, `current_sense.init()`, and the zeros found by the calibration | both must work; the voltage of the amplifiers without current | one fails, or a zero is off by one step of the ADC or more |
| <a name="gd32_motor-pwm"></a>PWM | sets of duty cycles, each edge of the pins timed | the duty cycles, the dead time and the frequency asked | a pulse or the dead time is wrong, both sides of a phase are on at once |
| <a name="gd32_motor-phase-states"></a>phase states | each phase switched off, or one side only, and all off | the outputs that must be on | another output is on |
| <a name="gd32_motor-currents"></a>currents | sets of currents, duty cycles that change, the instant of each reading | the current given to each phase, the time during which its low side conducts | a current is wrong, or is read at the wrong time |
| <a name="gd32_motor-other-pin"></a>other pin | another analog pin, or an analog sensor, read in between | its voltage, its angle | off by more than a few steps |
| <a name="gd32_motor-currents-with-analogread"></a>currents with analogRead | the currents after an `analogRead()` of another pin | the current given | a current is wrong |

<a name="stm32_watchdog"></a>
### Watchdog of an STM32 (`stm32_watchdog`)

The `IWatchdog` library of the STM32 Arduino core resets the processor when the program has not come back for 100 ms. It is started after `initFOC()`.

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="stm32_watchdog-reset"></a>reset | loop of a motor that reloads the watchdog at each turn, then (`loop_stops`) a program that stops | no reset, then one 100 ms after the last reload | a reset while the loop runs, none when it stops, or 2 % too early or too late |
| <a name="stm32_watchdog-start-up"></a>start-up | `initFOC()` with a rotor that follows the voltages | it must succeed | it fails. Its duration, about 3 s, is written in the report: a watchdog started before must be longer |

<a name="stm32_bus"></a>
### Magnetic sensors on the SPI and I2C of an STM32 (`stm32_bus`)

`MagneticSensorSPI` and `MagneticSensorI2C` run with the real `SPI` and `Wire` libraries of the STM32 Arduino core, on a simulated SPI and I2C
([docs/stm32.md](stm32.md)). The test plays the sensor: AS5047 and MA730 (SPI, 1 MHz asked), AS5047 with an encoder read by interrupts, AS5600 (I2C)
at 100 kHz and at 400 kHz, with `Wire.setClock()` before or after `init()`, unplugged for one reading, or with the data line held low.

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="stm32_bus-position"></a>position | one turn of the magnet, `update()` at each step | the angle given by the sensor | off by more than one step of the sensor |
| <a name="stm32_bus-signals"></a>signals | looks at each byte and at the chip select pin; counts an encoder at the same time | the mode of the chip, 16 bits per frame | a byte in a wrong mode or without chip select, a count lost |
| <a name="stm32_bus-clock"></a>clock | measures the clock of the bus | the clock asked | SPI: faster than asked, or under 40 % of it; I2C: under 55 % or over 120 % |
| <a name="stm32_bus-sensor-silent"></a>sensor silent | the sensor does not answer for one reading, then works again | the angle before, then the angle of the sensor | the angle jumps, one reading stops the program for more than 1 ms (sensor unplugged), or the angle stays wrong |

The report also gives the time of one `update()`. When a line of the I2C is held low, the Arduino core waits for about 0.2 s: this is written in the
report and is not a failure, because the library has no part in it.

<a name="stm32_two_motors"></a>
### Two motors on one STM32 (`stm32_two_motors`)

Two motors, each with its driver, its low-side current sense (three amplifiers) and its ADC. 25 kHz PWM, one step of the ADC is 16 mA. All the
checks are made for each motor. First the currents are given; then two small motors (0.5 ohm, 0.5 mH, 7 pole pairs) are calculated from
the compare registers of the timers.

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="stm32_two_motors-start"></a>start | `driver.init()`, `linkDriver()`, `current_sense.init()`, twice | the reference manuals: the processor can start the ADC from all these timers | a motor is refused |
| <a name="stm32_two_motors-zero"></a>zero | the zeros found by the calibration of the library | the voltage of the amplifiers without current | off by more than 0.4 step of the ADC |
| <a name="stm32_two_motors-currents"></a>currents | four sets of currents and duty cycles, different for the two motors | the current given to each phase | off by more than 2.5 steps |
| <a name="stm32_two_motors-instant"></a>instant | instant of the first conversion of each period, 20 periods | the middle of the time when the low side of this motor conducts | not one conversion with the low side on per period, or more than 0.3 us from the middle (plus half of the dead time) |
| <a name="stm32_two_motors-age"></a>age | the currents change at 12 instants of the PWM period | the time until all are read right | more than 1.3 PWM period (the two motors can share an ADC) |
| <a name="stm32_two_motors-closed-loop"></a>closed loop | both motors with `foc_current`, targets of 1 to 3 A in both directions, one changed at a time; then motor 1 is disabled and enabled three times while motor 2 runs | the true currents of the motors | more than 0.1 A from the target |
| <a name="stm32_two_motors-duty-changes"></a>duty changes | 1000 readings while the duty cycles of both motors are written at every instant of the PWM period, then the instant again; made last | the currents given | a reading is off by more than 2.5 steps |

<a name="math"></a>
<a name="esp32_pwm"></a>
### PWM of the ESP32 (`esp32_pwm`, `esp32_pwm_ledc`, `esp32_pwm_software`, `esp32_pwm_c3`, `esp32_pwm_c6`)

Every edge of the pins during whole periods, for five sets of duty cycles, 0 and 100 % included. After the start of each motor, the motors before it are checked again.

| column | what the test does | what must come out | fails when |
|---|---|---|---|
| <a name="esp32_pwm-start"></a>start | `_configure...PWM()` of each motor | accepted: the chip has enough outputs. ESP32-C6, two frequencies: refused, its timers share one clock divider | the contrary |
| <a name="esp32_pwm-frequency"></a>frequency | time between the pulses | the frequency asked for this motor | off by more than 0.1 % |
| <a name="esp32_pwm-duty-cycle"></a>duty cycle | part of the time when the pin is high; 6PWM: mean of the two sides | the duty cycle asked | off by two steps of 10 bits (0.2 %) or more |
| <a name="esp32_pwm-same-middle"></a>same middle | middle of the pulses of the phases, or of the two outputs of a coil | the same instant, as the low-side current sense needs | 0.2 % of the period apart or more |
| <a name="esp32_pwm-dead-time"></a>dead time | 6PWM: both sides of a phase | never on together; both off between `dead_zone` / 2 and `dead_zone` at each edge | outside, or on together |
| <a name="esp32_pwm-phase-states"></a>phase states | 6PWM: phase B off, high side only, low side only, on again | the sides asked, the other phases unchanged | off by more than 3 % of the time |

<a name="esp32_current"></a>
### Current sense of the ESP32 (`esp32_current`, `esp32_current_software`, `esp32_current_ledc`, `esp32_current_c3`, `esp32_current_c6`)

The currents are given (no motor). A low-side amplifier shows its current only while the low side conducts. One step of the ADC is 16 mA.

| column | what the test does | compared with | fails when |
|---|---|---|---|
| <a name="esp32_current-start"></a>start | `driver.init()`, `current_sense.init()` of each motor | both must work; low-side with LEDC: the library has none, it must refuse; ESP32-C6: one low-side sense, the second motor must be refused; `inline_adc2`: may be refused | one of them fails, or does not refuse |
| <a name="esp32_current-zero"></a>zero | the zeros found by the calibration of the library | the voltage of the amplifiers without current | off by 1.5 steps or more |
| <a name="esp32_current-currents"></a>currents | four sets of currents, each phase read five times by `getPhaseCurrents()` | the current given to this phase | off by more than 2.5 steps |
| <a name="esp32_current-instant"></a>instant | low-side: the conversions of 60 periods. The instant and the part of the time taken by the interrupts are noted, they rest on [estimates](esp32.md#what-is-not) | one phase in each period, in turn | a phase read less than 19 times |
| <a name="esp32_current-currents-with-analogread"></a>currents with analogRead | the same currents with another pin or an analog sensor read in between; at 10 kHz, also read 300 times right after that pin, at every moment of the PWM period | the same | the same |
| <a name="esp32_current-other-pin"></a>other pin | that other pin, or the angle of the sensor | its voltage, the angle | off by more than 2 steps, or 0.01 rad |
| <a name="esp32_current-encoder"></a>encoder | an encoder of 2048 pulses turns at 300 then at 720 rpm for 50 ms, next to the low-side sense | the angle turned | off by more than 0.01 rad |

<a name="avr"></a>
### Arduino Uno and Mega (`avr_numbers`, `avr_clock`, `avr_motor`, `avr_halls`, `avr_current`)

The program of the chip in an emulator: [chips.md](chips.md). `avr_numbers` compares what the chip calculates with the exact values, and lists every check.

| column | what the test does | what must come out | fails when |
|---|---|---|---|
| <a name="avr-usual"></a>usual | the sine and cosine, the currents, the voltages or the sensor at normal values | the exact value | the difference is above the limit written in the check |
| <a name="avr-negative"></a>negative | the same with negative values, or the shaft turning backwards | the same | the same |
| <a name="avr-negative-angle"></a>negative angle | an electrical angle below 0 | the same | the same |
| <a name="avr-several-turns"></a>several turns | an angle beyond one turn | the same | the same |
| <a name="avr_motor-clock"></a>clock | `_delay(100)`, then `_micros()` read without a pause for 50 ms | the true time of the chip; a clock that never goes back | off by more than 1 %; a reading lower than the one before |
| <a name="avr_motor-start"></a>start | `init()` of the current sense, `initFOC()` | must work | one of them fails |
| <a name="avr_motor-motor"></a>motor | 20 then -10 rad/s, one turn forward then two back, or 0.3 A | the true speed, angle or current of the simulated motor | off by more than 2 % (speed), 0.05 rad (angle), 10 % (current) |

### Calculations (`math`)

One row per function. Each cell holds the worst result over all the values of that kind, compared with the textbook formula in
double precision. Limits, the same in every column of the table:

| function | fails when the difference is above |
|---|---|
| Clarke, currents of a hybrid stepper | 0.001 % of the current |
| Park (`getFOCCurrents`) | 0.2 % of the current |
| `getDCCurrent` | 6 % of the current (it uses the approximate `_sqrt`); its sign must be the one of the q current |
| modulation: voltage vector, centering | 0.3 % of the largest voltage; 1 mV (pulled to 0: lowest duty cycle 0.1 %) |
| `Trapezoid_120`, `Trapezoid_150`, centered and pulled to 0 | direction of the voltage: 30°; there must be a voltage |
| PID | output: 1e-6 for P and the limit, 1e-3 for the integral and the ramp; 1 % of the integral with a measured sampling time |
| low-pass filter | 0.5 % of the step after one time constant, 0.1 % at the end; first output: 0.01 % |

| column | what the test does | detail by function |
|---|---|---|
| <a name="math-usual"></a>usual | normal values | Clarke: 1 A at 579 angles, with 3 sensors, and with 2 sensors on any two phases. Park, modulation: positive angles within a turn, away from the sector limits. PID: each term alone, limit, ramp, reset, sampling time, first output after a pause of 0.4 s and `reset()`: the pause must not count (0.02 for an integral gain of 10). Filter: a step, the first call of a new filter, and the first call after a pause |
| <a name="math-0"></a>0 | an input that is exactly 0 | Clarke: a measured phase reads exactly 0 A while 1 A flows in the two others. Park, modulation: electrical angle of exactly 0. PID: no error |
| <a name="math-negative"></a>negative | negative values | Park, modulation: negative q current or voltage. PID: negative error, ramp downwards |
| <a name="math-negative-angle"></a>negative angle | electrical angle down to -2 turns | Park, modulation: `_sin()` of the library is 0 there on an ARM processor (known bug), not on a PC |
| <a name="math-small"></a>small | very small values | Clarke: 0.01 A. Modulation: 2 % of the largest voltage. PID: error of 1e-6 |
| <a name="math-large"></a>large | very large values, saturation | Clarke: 40 A. Modulation: 1.05 to 100 times the largest voltage; the duty cycles must stay between 0 and the limit, the voltage must keep its direction (30° centered, 60° pulled to 0) and at least 99.5 % of the linear maximum. PID: error of 100; the integral stops at the limit and leaves it at once |
| <a name="math-sector-limit"></a>sector limit | electrical angle on a multiple of 30°, and 0.0001 rad before and after it | the angles where the modulation and the Park transform change formula or sign |
| <a name="math-several-turns"></a>several turns | electrical angle between one and two turns | an angle that the caller has not brought back within one turn |

<a name="observer"></a>
### Sensorless observer (`observer`)

The observer receives the voltages and currents of the hub motor turning at 10 rad/s with 1 A, every 100 us. One row per way of giving
the values of the motor: before the constructor of the observer, or after it.

| column | what the test does |
|---|---|
| <a name="observer-usual"></a>usual | 4 s forward. During the last 2 s the electrical angle must stay within 0.1 rad of the true one |
| <a name="observer-negative"></a>negative | the same backward |

<a name="observer_motion"></a>
### Sensorless observer, position and speed (`observer_motion`)

The observer receives the voltage and currents that a motor turning at the given speed really has over each call. Three motors: hub
(15 pole pairs), outrunner (7 pole pairs, 294 rpm/V, 20 A), drone motor (7 pole pairs, 1700 rpm/V). Its flux starts at 0: nothing is judged during the first
60 electrical turns. **Fails** when the electrical angle the control uses, or the position with its turns, is off by more than 0.15 rad electrical
(8.6°), or the speed by more than 3 % plus 0.0001 rad per call.

| column | what the test does |
|---|---|
| <a name="observer_motion-usual"></a>usual | hub, 20 rad/s |
| <a name="observer_motion-negative"></a>negative | hub, -20 rad/s |
| <a name="observer_motion-slow"></a>slow | hub, 1 rad/s |
| <a name="observer_motion-reversal"></a>reversal | hub, from 10 to -10 rad/s and back, 5 times, without a stop |
| <a name="observer_motion-high-speed"></a>high speed | outrunner, 7000 rpm both ways, one call every 100 us |
| <a name="observer_motion-large-steps"></a>large steps | more than 72 electrical degrees between two calls, less than 180: outrunner at 6500 rpm every 330 us, drone motor at 24 000 rpm every 100 us |
| <a name="observer_motion-zero-crossing"></a>zero crossing | hub, back and forth over the start of the first turn |
| <a name="observer_motion-many-turns"></a>many turns | outrunner, 20 minutes at 7000 rpm (140 000 turns), 0.1 A of noise on the currents |
| <a name="observer_motion-clock-overflow"></a>clock overflow | hub, `micros()` passes 2^31 and 2^32 while the motor turns |
| <a name="observer_motion-fast-loop"></a>fast loop | hub, one call every 30 us, 20 then -20 rad/s |
| <a name="observer_motion-slow-loop"></a>slow loop | outrunner, 5000 rpm, one call every 330 us (time of a loop on an STM32F103) |

<a name="smoothing"></a>
### SmoothingSensor (`smoothing`)

A shaft with 7 pole pairs moves at an exact speed; `update()` and the speed of the motor are calculated as `loopFOC()` and `move()` do. *Halls*: the
pulses come at their exact time, the sensor gives the middle of the hall position. *Slow sensor*: exact angle, read once in 10 calls. Unit: one hall position, 60°
electrical. **Fails** when, 50 ms after the speed has settled (1.5 s for *slow*), the angle is off by more than 0.1 position (6°) or the speed by more than 5 %; and, before that,
when the angle is off by more than 1.05 position (halls) or twice the movement between two readings (slow sensor): the class can only extend the last speed.

| column | what the test does |
|---|---|
| <a name="smoothing-usual"></a>usual | 30 rad/s, one call every 100 us |
| <a name="smoothing-negative"></a>negative | the same backward |
| <a name="smoothing-slow"></a>slow | 1.5 rad/s, both ways |
| <a name="smoothing-standstill"></a>standstill | stopped, 30 rad/s, stopped, -30 rad/s, stopped |
| <a name="smoothing-reversal"></a>reversal | the direction changes 9 times, at different places between two halls |
| <a name="smoothing-sensor-reversed"></a>sensor reversed | `sensor_direction` CCW, both ways |
| <a name="smoothing-high-speed"></a>high speed | halls: 7000 rpm, slow sensor: 950 rpm, both ways |
| <a name="smoothing-zero-crossing"></a>zero crossing | back and forth over the angle 0 |
| <a name="smoothing-many-turns"></a>many turns | one minute at the high speed |
| <a name="smoothing-clock-overflow"></a>clock overflow | `micros()` passes 2^31 and 2^32 while the shaft turns |
| <a name="smoothing-fast-loop"></a>fast loop | one call every 30 us |
| <a name="smoothing-slow-loop"></a>slow loop | one call every 1 ms (slow sensor: 500 us) |

<a name="drivers_top_speed"></a>
### SmoothingSensor and observer, top speed (`drivers_top_speed`)

`foc_current` on the simulated motor, inline current sense. `wheel`: hoverboard wheel, 2 A, 450 rpm. `outrunner`: 5065 size motor of 30 mΩ, 20 A, 7500 rpm, estimated
values. `drone`: 2306 size motor, 5 A, on 8 V, 13 600 rpm. One loop every 100 us, the time measured on a B-G431B-ESC1; 50 us for the drone motor. A magnetic sensor
brings the motor to 30 % of its speed without load, then only the tested sensor is used: a start from standstill without a sensor is not judged. The exact values of the
motor are given to the observer. The steps:

- *speeding up*, constant current up to 85 % of the speed without load. **Fails** when the electrical angle the control uses is off by more than 10° on average or
  30° at worst, when less than 95 % of the current of the motor is on the q axis, or when it is below 70 % of the target;
- *top speed*, the same for 0.3 s more: 20° on average, 45° at worst, because the voltage runs out; 90 % of the speed without load must be reached;
- *speed control*, 70 % then 40 % of the top speed: same limits as speeding up, but 12° on average; mean speed within 2 %, lowest and highest within 10 % of each other.

| column | what the test does |
|---|---|
| <a name="drivers_top_speed-usual"></a>usual | forward |
| <a name="drivers_top_speed-negative"></a>negative | backward |

<a name="extremes"></a>
### Extreme values and accuracy (`extremes`)

One row per function. A number that does not fit in the integer it is converted to, or a read outside a table, is a failure in every
column but *infinite* and *NaN*, where only the read outside a table is. Limits against the true result, unless a column says otherwise:
`_sin`, `_cos`, `_sincos` 0.0005; `_atan2` 0.001 rad; `_normalizeAngle` 1e-6 rad and within 0 and 2 pi; `_sqrt` 4 %; `_sign`, `_round`, `_constrain`
exact; direction of the voltage 0.01 rad (`SinePWM`, `SpaceVectorPWM`) or 30° (trapezoidal).

| column | what the test does | detail by function |
|---|---|---|
| <a name="extremes-usual"></a>usual | normal values, as a base for the other columns | sine, cosine and `_atan2`: about 1000 angles over a turn. `_sqrt`: 0.1 to 100 |
| <a name="extremes-0"></a>0 | an input of exactly 0, and of -0 | `_atan2(0, 0)`: any angle is right, but it must be a number |
| <a name="extremes-one-0"></a>one 0 | `_atan2` with only one of its two inputs at 0 | the four axes, with lengths from 1e-30 to 1e30 |
| <a name="extremes-negative"></a>negative | negative values | sine, cosine: 0 to -1 turn. Modulation: every sector limit down to -1 turn. `_sqrt(-1)` has no right answer: noted |
| <a name="extremes-small"></a>small | the smallest numbers a `float` can hold, up to 1e-4 | none may become 0 where the sign counts (`_sign`), or stop the program |
| <a name="extremes-large"></a>large | large values that a long run can give | angles of 10 to 10 000 rad (`_normalizeAngle`: 100 000). Sine and cosine: 0.005, because a `float` this large has fewer decimals. `_round`: up to 16 777 216 |
| <a name="extremes-very-large"></a>very large | huge values, up to the largest `float` (3.4e38) | sine and cosine: 500 000 to 10 000 000 rad, limit 0.5. PID and filter: one input of 1e30, then 2000 normal ones; the output must be the same as without it (0.001) |
| <a name="extremes-sector-limit"></a>sector limit | every multiple of 30°, and the nearest numbers a `float` can hold beside it | functions: the number just before and just after. Modulation: the seven next ones |
| <a name="extremes-infinite"></a>infinite | an infinite input | no right answer: what comes out is noted. `_sign` and `_constrain` have one. PID and filter: fail when the output is still not a number after 2000 normal inputs |
| <a name="extremes-nan"></a>NaN | an input that is not a number (0/0, a failed calculation) | same rules as *infinite*; `reset()` must also clean the PID |
| <a name="extremes-after-nan"></a>after NaN | modulation: one call with a NaN angle, then a normal one | nothing of the bad call may be left: the direction of the voltage must be right again |
| <a name="extremes-accuracy"></a>accuracy | largest error of `_sin`, `_cos`, `_sincos`, `_atan2`, `_sqrt` over the whole range they are used in | about a million values against the true functions in double precision. Fails above 0.018 % (sine, cosine), 0.0125° (`_atan2`), 3.5 % (`_sqrt`), or when the mean error is above 0.0055 %, 0.0042°, 2.4 %. Details in *Accuracy* above |

<a name="integer_macros"></a>
### Macros with integers (`integer_macros`)

`_sign` and `_constrain` (between -5 and 5) given integers instead of `float`. The result must be exact.

| column | what the test does |
|---|---|
| <a name="integer_macros-usual"></a>usual | the value 7 |
| <a name="integer_macros-0"></a>0 | the value 0 |
| <a name="integer_macros-negative"></a>negative | the value -7 |
| <a name="integer_macros-large"></a>large | `_sign` of 2 000 000 000, close to the largest 32 bit integer |

<a name="serial"></a>
### Monitoring and commands (`serial`)

What `monitor()` writes, and what the `Commander` does with a line it receives. One row per function.

| column | what the test does |
|---|---|
| <a name="serial-usual"></a>usual | normal lines. `monitor()`: 256 lines, 1 line every 1 and 10 calls, the voltage of the motor with and without it. `Commander`: targets with one to three values in the six motion modes, list, decimals, echo, output modes; values of the motor, monitoring, down-sampling and modulation read and set; a mode number that does not exist must be refused; a limit of 0.5 A or 0.5 V; the resistance measured by `MFP` must be the one of `characteriseMotor()`, for a BLDC and a stepper motor (a motor that is only a resistor). Every other command of the motor: custom and `angle_nocascade` modes, times, inductances, offsets of the sensor, parts of the `Commander` used alone (`scalar()`, `pid()`, `lpf()`, `motion()`), a calibration that fails; 20 commands; a motor without a sensor |
| <a name="serial-sensor-reversed"></a>sensor reversed | the offsets of the sensor (`MSM`, `MSE`) with a sensor mounted the other way round |
| <a name="serial-negative"></a>negative | `Commander`: a current limit of -0.5 A, a voltage limit of -0.5 V. Refusing the value or taking its size are both right; the velocity controller must give 0 without an error, and never more than the limit it had |
| <a name="serial-nan"></a>NaN | the same with `nan` as the limit: there must still be one |
| <a name="serial-0"></a>0 | `monitor_downsample` at 0: nothing is written |
| <a name="serial-large"></a>large | long lines. 16 characters: taken. 28 characters, more than `MAX_COMMAND_LENGTH`: target and limits stay as they were. A 21st command: the first 20 must still answer |

<a name="torque_loop"></a>
### Feed-forward, open loop, stop and limits (`torque_loop`)

The voltage for readings that do not change. One row per kind of feed-forward, with one or several `loopFOC()` for each `move()`.

| column | what the test does |
|---|---|
| <a name="torque_loop-usual"></a>usual | target 1 V or 1 A, feed-forward of 0.2 on q and 0.4 on d, in the four torque modes. Open loop: 0.2 s at 10 rad/s, then the stop at the target |
| <a name="torque_loop-negative"></a>negative | the same with a negative feed-forward, or turning backward |

<a name="sensors"></a>
### Position and speed of the sensors (`sensors`)

A shaft described by the test moves step by step at an exact speed; the sensor class receives its pulses, or its angle, at their exact
time. One row per sensor. Compared with the exact position and speed of the shaft, at each `update()`. Limits, the same in every column:

- position: 0.02 step of the sensor (one count per line: 4 steps more, the size of a line), and `getAngle()` must agree;
- speed of one reading: 3 % (hall, encoder), 50 % (hall without interrupts, which only sees the time of its own calls), 0.2 % and one
  step of the sensor (magnetic); mean speed: 1 %;
- at standstill the speed must be exactly 0: after 0.1 s (encoder), 2.6 times the last step (hall), at once (magnetic).

| column | what the test does |
|---|---|
| <a name="sensors-usual"></a>usual | 400 steps forward, 800 backward, at a normal speed, `update()` every 150 us |
| <a name="sensors-slow"></a>slow | very low speed: one hall step per second, one encoder step every 20 ms; then a stop, then backward |
| <a name="sensors-standstill"></a>standstill | stopped at power-up, then short movements with 0.5 s stops between them |
| <a name="sensors-long-standstill"></a>long standstill | stopped for two hours, one `update()` per minute, then a movement: the overflows of the clock must not give a speed |
| <a name="sensors-reversal"></a>reversal | changes of direction, at different places between two positions (encoder with index: also across the index) |
| <a name="sensors-vibration"></a>vibration | the shaft shakes 1000 times on the limit between two positions: no step may be gained or lost. The speed is judged once the shaft is still |
| <a name="sensors-high-speed"></a>high speed | the fastest the class can follow, both ways: a hall step every 60 us, an encoder step every 4 us, 0.15 turn between two readings of a magnetic sensor |
| <a name="sensors-zero-crossing"></a>zero crossing | movements and vibration around position 0, then a whole turn: the number of turns must stay right |
| <a name="sensors-many-turns"></a>many turns | 6000 turns forward, then a normal movement: the position must still be exact far from the start |
| <a name="sensors-negative-turns"></a>negative turns | the same, 6000 turns backward |
| <a name="sensors-clock-overflow"></a>clock overflow | `micros()` passes 2^31 then 2^32 (back to 0), while the shaft moves and while it is stopped |
| <a name="sensors-fast-loop"></a>fast loop | `update()` every 30 us: many calls between two steps |
| <a name="sensors-slow-loop"></a>slow loop | `update()` every 5 ms: many steps between two calls (not for halls without interrupts, which miss steps) |
| <a name="sensors-failed-reading"></a>failed reading | angle sensor: one to three readings in a row give an error (a negative angle), now and then. They must be ignored, the position and speed after them must be right |
| <a name="sensors-first-index"></a>first index | encoder with index: the first passage makes the index the zero. The position must be counted from it, the speed must not see the jump, `needsSearch()` must change from 1 to 0 |
| <a name="sensors-first-index-backwards"></a>first index backwards | the same, the index first met while turning backward |
| <a name="sensors-invalid-state"></a>invalid state | hall sensor: noise puts the three signals at the same level (000 or 111), a state that does not exist, for an instant or until the next position. The position must stay right |
| <a name="sensors-missed-interrupt"></a>missed interrupt | hall sensor: one interrupt is not served, 24 times, at every place of the electrical turn and both ways. The position must be right again two steps later |
| <a name="sensors-power-up"></a>power-up | hall sensor: the rotor in each of the 6 positions at power-up. The angle must start within the first electrical turn |
| <a name="sensors-lost-pulses"></a>lost pulses | encoder with index: 12 steps are lost, five times. Each time the next index must put the position right again |

<a name="linear_hall"></a>
### Linear halls, position and speed (`linear_hall`)

A magnet moved by the test, two sine waves with different zeros and sizes, noise of 1 count. The position must be the one of the magnet within
the grain of the ADC and the time between the two readings, the mean speed within 1 %.

| column | what the test does |
|---|---|
| <a name="linear_hall-usual"></a>usual | 2 turns/s both ways, from three places of the turn |
| <a name="linear_hall-slow"></a>slow | 0.05 turn/s |
| <a name="linear_hall-vibration"></a>vibration | the shaft trembles at 64 places, some on the limit between two electrical turns: no turn may be counted |
| <a name="linear_hall-high-speed"></a>high speed | 144 electrical degrees between two readings (the limit is 180), or 0.15 turn |
| <a name="linear_hall-many-turns"></a>many turns | 100 turns both ways |

<a name="driver_sensors"></a>
### Angle sensors of the drivers library (`driver_sensors`)

Each chip is written from its datasheet, not from the driver ([chips.h](../sketches/targeted_driver_sensors/chips.h)): SPI mode, frames, parity, CRC, registers, time of a write.
It gives the angle of a magnet moved by the test. The driver is used as its README says, with one reading per ms. The bits themselves are right: the electrical side
of the bus, its speed and the time of each byte on SPI are not simulated.

| column | what the test does |
|---|---|
| <a name="driver_sensors-usual"></a>usual | `init()` starts the SPI bus and prepares the chip select, unless the README leaves it to the sketch; 64 places of the turn, within one step of the chip, the angle in the turn between 0 and 2π; the chip refuses no frame. `HallSensorAny`: 12 starts for each kind of halls, the kind must be found and one turn counted |
| <a name="driver_sensors-several-turns"></a>several turns | 6 turns at 3 turns/s: position and mean speed |
| <a name="driver_sensors-negative-turns"></a>negative turns | 12 turns the other way, down to a negative position |
| <a name="driver_sensors-high-speed"></a>high speed | 50 turns/s |
| <a name="driver_sensors-slow"></a>slow | 0.02 turn/s |
| <a name="driver_sensors-settings"></a>settings | each setting, compared with the register in the chip, then read back; the flags |
| <a name="driver_sensors-lost-reading"></a>lost reading | one reading not answered, or damaged when the driver checks it, at 16 places: the position must not jump |
| <a name="driver_sensors-vibration"></a>vibration | `HysteresisSensor`: a trembling smaller than the hysteresis must not be seen |

<a name="gate_drivers"></a>
### Gate driver chips (`gate_drivers`)

Only the registers and the pins: the transistors are not simulated.

| column | what the test does |
|---|---|
| <a name="gate_drivers-usual"></a>usual | `init()` and `enable()` as in a sketch: bus started, SPI mode of the chip, PWM mode in the chip |
| <a name="gate_drivers-enable-pin"></a>enable pin | the same with the enable pin wired: the chip must drive the motor after `enable()` and not after `disable()`. The DRV832x sleeps and loses its registers when this pin is low |
| <a name="gate_drivers-settings"></a>settings | every value of every setting: it must arrive in its own bits of the register, leave the others alone, and be read back; lock, flags, `clearFault()` |
| <a name="gate_drivers-fault"></a>fault | SimpleFOCNano: fault pin, its interrupt, `clearFault()` |

<a name="driver_comms"></a>
### Registers, telemetry and settings (`driver_comms`)

| column | what the test does |
|---|---|
| <a name="driver_comms-usual"></a>usual | every register of [REGISTERS.md](https://github.com/simplefoc/Arduino-FOC-drivers/blob/dev/src/comms/REGISTERS.md) written, read, and compared with the variable of the motor and with the size announced; two motors; an error, then a good message. Telemetry: text, header, number of sendings. Settings: saved, erased, loaded, in a CAT24C64 with pages of 32 bytes |
| <a name="driver_comms-no-sensor"></a>no sensor | the same with a motor without a sensor |
| <a name="driver_comms-several-turns"></a>several turns | `REG_POSITION` after 2 turns |
| <a name="driver_comms-negative-turns"></a>negative turns | `REG_POSITION` below 0 |
| <a name="driver_comms-115200-bauds"></a>115200 bauds | the bytes come one by one, slower than the loop: a register written, the motor stopped |
| <a name="driver_comms-0"></a>0 | the number 0 in text |
| <a name="driver_comms-small"></a>small | `.5` |
| <a name="driver_comms-negative"></a>negative | negative numbers in text |
| <a name="driver_comms-large"></a>large | a million in text; one telemetry more than the table can hold |
| <a name="driver_comms-many-digits"></a>many digits | `0.30000000000000004`, as Python writes 0.1 + 0.2 |
| <a name="driver_comms-lost-reading"></a>lost reading | I2C: the other board does not answer |

<a name="driver_utilities"></a>
### Small classes of the drivers library (`driver_utilities`)

| column | what the test does |
|---|---|
| <a name="driver_utilities-usual"></a>usual | `PreciseAngle`: conversions, sums, turns counted. `TrapezoidalPlanner`: arrives, within its speed and accelerations; a target changed on the way. `GenericVoltageSense`: gain, offset, filter |
| <a name="driver_utilities-negative"></a>negative | the same with negative angles and movements |
| <a name="driver_utilities-high-speed"></a>high speed | nearly a fifth of a turn between two calls |
| <a name="driver_utilities-high-speed-negative"></a>high speed, negative | the same backward |
| <a name="driver_utilities-small"></a>small | a movement too short to reach the top speed |
| <a name="driver_utilities-large"></a>large | far from 0: one step after 10 000 turns, a movement that starts at 500 rad |
| <a name="driver_utilities-0"></a>0 | already at the target |

<a name="user_functions"></a>
### Steps and direction, functions of the user (`user_functions`)

| column | what the test does |
|---|---|
| <a name="user_functions-usual"></a>usual | steps up to 100 000 per second: the count, the value and the attached variable must be exact; falling edge; software interrupt, as in the example of the library. `GenericSensor` and `GenericCurrentSense`: the functions of the user are called in the right order, given in the constructor or afterwards; angle; offsets taken off, d and q currents over one electrical turn, 2 and 3 sensors |
| <a name="user_functions-0"></a>0 | no step received |
| <a name="user_functions-negative"></a>negative | steps the other way, down to a negative position |
| <a name="user_functions-large"></a>large | from how many steps one more is not seen in the value, a `float` (noted) |
| <a name="user_functions-reversal"></a>reversal | 100 changes of direction |
| <a name="user_functions-reading-failed-at-power-up"></a>reading failed at power-up | the first one to six readings of the sensor fail (a negative angle), the shaft does not move: position right and speed 0 as soon as it works |

<a name="utility_examples"></a>
### Utility examples of the library (`utility_examples`)

The sketches of `examples/utils` are compiled as they are, with the function declarations the Arduino IDE adds. [tests/utility_examples.yaml](../tests/utility_examples.yaml)
says what each one is connected to and what happens to it: the shaft turned by hand, steps, currents, lines typed on the serial port. The examples for the second bus
of an STM32 or an ESP32 are played on the generic board, with two sensors on two simulated buses: the sketch is tested, not the bus driver of the processor.

| column | what the test does |
|---|---|
| <a name="utility_examples-runs"></a>runs | the sketch compiles, starts, and runs to the end (or stops where it says so) |
| <a name="utility_examples-angle"></a>angle | the angle printed must follow the shaft, turned by hand both ways; the motor must go where the sketch or the steps send it |
| <a name="utility_examples-speed"></a>speed | the speed printed, or that of the motor, must be the true one |
| <a name="utility_examples-values"></a>values | what the sketch measures or sets: range of a sensor, duty cycles, currents, KV, pole pairs, zero and direction of the sensor, cogging, resistance and inductance, against those of the simulated motor |
| <a name="utility_examples-commands"></a>commands | the answer to each line typed |

<a name="reading"></a>
### Reading of a magnetic sensor

The test moves the magnet, the simulated chip answers. Compared with the true angle of the magnet. Common limits:

- angle at rest, 128 places around the turn: 1.5 steps of the sensor (PWM: 1.5 times what 1.7 us of pulse is worth);
- angle turning, both ways: it must be one the magnet had since the oldest instant the sensor can know (I2C 0.2 ms, 0.6 ms on a slow
  bus; analog 0.05 ms; PWM two periods with interrupts, one with `pulseIn()`), with the same margin; the number of turns must be right;
- mean speed turning: 1 %;
- after a fault: 0.02 turn, during the fault and afterwards.

| column | what the test does |
|---|---|
| <a name="read_spi"></a><a name="read_spi-usual"></a>`read_spi`: usual | magnet at rest then turning at 10 turns/s both ways, with the settings of the library for this chip, then with the same values given by hand |
| <a name="read_spi-two-resolutions"></a>`read_spi`: two resolutions | the same with two sensors in one program, the first read with 12 bits, the second with 14 |
| <a name="read_i2c"></a><a name="read_i2c-usual"></a>`read_i2c`: usual | bus at 400 kHz, magnet at rest then turning at 10 turns/s both ways, with the settings of the library for this chip, then with the same values given by hand; the error code must be 0 |
| <a name="read_i2c-slow-bus"></a>`read_i2c`: slow bus | the same turning magnet with the bus at 100 kHz |
| <a name="read_i2c_faults"></a><a name="read_i2c_faults-one-reading-not-answered"></a>`read_i2c_faults`: one reading not answered | the chip does not answer one reading, at 140 places of the turn. The angle must not jump, no turn may be gained or lost, and `currWireError` must report it for that reading only |
| <a name="read_i2c_faults-bus-held-low"></a>`read_i2c_faults`: bus held low | the bus is blocked during one reading, then free. `currWireError` must report it, then be 0; the angle must be right again (0.001 turn) |
| <a name="read_i2c_bus"></a><a name="read_i2c_bus-usual"></a>`read_i2c_bus`: usual | `checkBus()` on a free bus: must return 0, and the angle must be right afterwards (0.001 turn) |
| <a name="read_i2c_bus-blocked-chip"></a>`read_i2c_bus`: blocked chip | a chip holds the data line low until it gets some clock pulses. `checkBus()` must free it and return 0, and the angle must be right afterwards |
| <a name="read_i2c_bus-blocked-for-good"></a>`read_i2c_bus`: blocked for good | the data line stays low whatever is done: `checkBus()` must return 2 |
| <a name="read_i2c_bus-clock-line-held"></a>`read_i2c_bus`: clock line held | the clock line is held low by another device: `checkBus()` must return 1 |
| <a name="read_analog"></a><a name="read_analog-usual"></a>`read_analog`: usual | ADC values of 14 to 1020 over the turn, magnet at rest, turning at 10 turns/s both ways, then 0.2 s on the limit between the end and the start of the turn: no turn may be counted |
| <a name="read_analog-part-of-the-range"></a>`read_analog`: part of the range | the same with an output that only uses 102 to 921 |
| <a name="read_analog-noise"></a>`read_analog`: noise | the same with a noise of 1.5 ADC steps (standard deviation); the limits are 7.5 ADC steps larger |
| <a name="read_pwm"></a><a name="read_pwm-920-hz"></a><a name="read_pwm-115-hz"></a>`read_pwm`: 920 Hz, 115 Hz | PWM frequency of the chip. Magnet at rest, then turning both ways (one turn in 200 periods), with both constructors; at rest the mean speed must be under 0.01 turn/s, turning no reading may give more than 1.6 times the true speed |
| <a name="read_pwm-920-hz-100-us-between-two-readings"></a><a name="read_pwm-920-hz-700-us-between-two-readings"></a><a name="read_pwm-115-hz-100-us-between-two-readings"></a><a name="read_pwm-115-hz-700-us-between-two-readings"></a>`read_pwm`: 100 us, 700 us between two readings | without interrupts, the loop does something else between two readings, so that a reading starts anywhere in the PWM period: 200 angles at rest |
| <a name="read_pwm_faults"></a><a name="read_pwm_faults-one-pulse-missing"></a>`read_pwm_faults`: one pulse missing | one pulse does not come, at 140 places of the turn. The angle must not jump, no turn may be gained or lost |
| <a name="read_pwm_faults-interrupt-5-us-late"></a>`read_pwm_faults`: interrupt 5 us late | the interrupt of one edge is served 5 us late, as when another one is running: same rules |
| <a name="read_pwm_clock"></a><a name="read_pwm_clock-clock-overflow"></a>`read_pwm_clock`: clock overflow | `micros()` goes back to 0 while the magnet turns, both ways |

## Comparison with dev

The same cases are played on dev in the same run (`--against`, dev by default; nothing more when dev is the tested
library): no stored reference. ✅→❌ passed on dev and fails now, ❌→✅ the reverse, one symbol: same result. A known bug
only excuses the checks that fail on dev too. To test a change of Arduino-FOC-drivers: `--drivers simplefoc/Arduino-FOC-drivers@dev+pull/N
--against-drivers simplefoc/Arduino-FOC-drivers@dev`.

## Changing the cases

[tests/targeted.yaml](../tests/targeted.yaml): motors, families and their axes; a new value in an axis is a new case.
`columns` says which checks each step of the report holds. A new check goes in
[sketches/targeted](../sketches/targeted/targeted.ino) or
[sketches/targeted_math](../sketches/targeted_math/targeted_math.ino) (6PWM: `sketches/targeted_six_pwm`, STM32 timers:
`sketches/targeted_stm32`, STM32 current sense: `sketches/targeted_stm32_adc`, two motors: `sketches/targeted_stm32_two_motors`, control of a motor and serial port: `sketches/targeted_control`). A bug of the library that is already known is
listed under `known_bugs` with the check it breaks: it is shown, and does not fail the run (`chance`: checks that pass or fail with the instant of the
start, on dev too; no change is blamed or praised for them). Before that, show it is
one: the same case passes with the suspected line corrected.

`python3 selftest/test_targeted.py` breaks the library on purpose in 71 places
([selftest/mutants_targeted.yaml](../selftest/mutants_targeted.yaml)); the targeted tests must see each one.
