# Simulated hardware

The library is compiled with `g++` for the PC. Its generic hardware functions are weak symbols; this repository
provides strong ones that talk to a simulated board ([sim/hal.cpp](../sim/hal.cpp)), so no line of the library or of
the examples is changed:

| Virtual module | What the library calls | What the simulation does |
|---|---|---|
| PWM driver | `_configure3PWM`, `_writeDutyCycle3PWM`, enable pin | a 3-phase inverter switching every PWM period, optional dead time; with the enable pin off, only the body diodes conduct: the current stops, unless the back-EMF is higher than the bus voltage, then it is rectified into the bus |
| 6PWM driver | `_configure6PWM`, `_writeDutyCycle6PWM`, enable pin | the same inverter with its six transistors driven one by one: a phase can float or have a single side on (`PhaseState`), dead time made by the timer (default) or by the code (`six_pwm_software: 1`), diodes conducting while both are off |
| Stepper driver | `_configure2PWM` / `_configure4PWM`, their `_writeDutyCycle`, direction and enable pins | two H-bridges: coil voltage = signed duty x bus, averaged over the PWM period (slow decay); optional dead time `td`, averaged too (not on the simulated STM32: ideal bridges there); a disabled bridge lets the coil current decay through the diodes; it flows again when the back-EMF is higher than the bus voltage |
| Current sense | `analogRead` of the inline sense pins; `_configureADCLowSide`, `_driverSyncLowSide`, `_readADCVoltageLowSide` for low-side sense | true phase current (stepper: coil A and B current; low-side sense on a stepper H-bridge: its size only, the shunt sits in the common return) x gain, 12-bit ADC by default (10 and 16 as variants), optional noise / gain / offset error. Low-side sense on a three phase motor: the current at the middle of the last PWM period, right only if the low side was on long enough ([faults.md](faults.md#low-side)) |
| Hall sensors | `digitalRead`, pin interrupts (`attachInterrupt`, PciManager) | edges from the true rotor angle, optional placement error and jitter |
| Encoder | A / B / index pins and interrupts | quadrature edges from the true angle, index once per turn |
| Magnetic sensor, SPI | `SPI.transfer16` (AS5047 / AS5147 protocol) | 14-bit angle with parity |
| Magnetic sensor, I2C | `Wire` (AS5600, AS5048B or MT6701: address, register pointer, two bytes); `checkBus()`: the two lines as pins | 12 or 14-bit angle; a reading takes the time of its bytes (0.12 ms at 400 kHz, 0.48 ms at 100 kHz, the default); no answer: error code and nothing to read |
| Magnetic sensor, analog | `analogRead` | voltage proportional to the angle, 10-bit ADC, 20 us per reading, optional noise |
| Linear hall sensors | `analogRead` of two pins | two sine waves of the angle, with their own zero and size |
| Magnetic sensor, PWM | pin interrupts, `digitalRead`, `pulseIn` | pulse length = angle at the rising edge (AS5600 at 920 Hz by default); `pulseIn` waits as in the Arduino cores, its timeout covers the whole wait |
| Serial | `Serial` | commands written by the scenario at given times; replies recorded |
| Clock | `micros`, `delay` | simulated time: each `loop()` lasts 100 us, each `micros()` call 1 us |
| Motor | (none) | dq model: R, L, kv, pole pairs, inertia, friction, cogging, back-EMF harmonics ([sim/model](../sim/model)) |
| Stepper motor | (none) | two coils 90 electrical degrees apart: R, L, torque constant, detent torque (one period per full step), pole pairs, inertia, friction ([sim/model/stepper.h](../sim/model/stepper.h)); motors with `stepper: 1` in [tests/motors.yaml](../tests/motors.yaml). Driven by a `BLDCDriver3PWM`, it is a hybrid stepper: coil voltages = leg A - leg C and leg B - leg C, leg C current = -(coil A + coil B); driver off, the diodes of the three legs decide together |

Simulator monitors check the true model state at every step (phase current, speed, NaN duty cycle or state) and a
scenario can inject faults: lost hall interrupts, swapped or unplugged hall wires, a blocking loop, a supply change,
a load torque.

Sketches that use the [Arduino-FOC-drivers](https://github.com/simplefoc/Arduino-FOC-drivers) library
(SmoothingSensor, MXLEMMING observer) get the folders they need from a pinned commit of it (`--drivers` to test
another). An example marked `arch: 32` is built as 32-bit code (`unsigned long` of 32 bits as on the MCUs: needs
`g++-multilib`), so a scenario can start the clock just before `micros()` wraps around. On GitHub every
example is 32-bit code, compiled [as for a board](phased.md#compiled-as-for-a-board).
