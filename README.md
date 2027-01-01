# Arduino-FOC-sim

[![Simulation suite](https://github.com/candas-agent/arduino-foc-sim/actions/workflows/tests.yml/badge.svg?branch=main)](https://github.com/candas-agent/arduino-foc-sim/actions/workflows/tests.yml?query=branch%3Amain) [![Self-tests](https://github.com/candas-agent/arduino-foc-sim/actions/workflows/selftest.yml/badge.svg?branch=main)](https://github.com/candas-agent/arduino-foc-sim/actions/workflows/selftest.yml?query=branch%3Amain)

**Regression tests for the [SimpleFOC](https://github.com/simplefoc/Arduino-FOC) library, on a PC, with no board
and no motor.** The library and its own example sketches are compiled unmodified for the PC and run against a
simulated driver, current sense, sensors and motor. Every scenario sends serial commands over time and measures what
the simulated motor really does (speed, angle, current, NaN, over-current). One command, or one click on GitHub, tells
whether a branch, a commit or a pull request still behaves like `dev`: about 880 scenarios in about 8 minutes on 4 cores.
It tests the **control code** (`BLDCMotor`, `StepperMotor`, `HybridStepperMotor`, PID, filters, `Commander`, the generic sensors and drivers). It does **not**
test timing or performance, or real drivers. The code of each processor is tested for some of them only, on simulated ones: a pass
here is not a proof that a version works on a board.

**New here?** [Test a pull request](docs/getting-started.md), in a browser or on your computer. What is played and what is not: [coverage](docs/coverage.md).
When a test fails, is it true? [False alarms](docs/false-alarms.md).

Three suites, each run on its own:

| suite | question it answers | size | command |
|---|---|---|---|
| examples | do the library examples still behave like `dev`? | about 880 scenarios (quick series: about 1 min) | `./run_tests.sh` |
| [phased](docs/phased.md) (end to end) | does every combination of motor, sensor, driver and mode work, from start-up to the limits? | about 1840 runs | `python3 suite/phased.py` |
| [targeted](docs/targeted.md) | which calibration or calculation is wrong? | about 1200 short cases, a few minutes | `python3 suite/targeted.py` |

Its goal is to find **bugs of the library**: not usage mistakes, not the physical limits of a motor or a sensor
(e.g. a hall sensor gives no angle between its edges), and not poor tuning. Checks are relaxed only where such a
limit is shown (and documented in [docs/phased.md](docs/phased.md)); a limit that does not hold, even with a poor
setting, is still reported.

```
$ ./run_tests.sh --lib pull/123 --series full
library pull/123: 4c1d...
  built in 6.1 s
  ran 877 scenarios in 780.2 s
  known bug                  edge_hub_hall/cs_pins_swapped
  ...
877 scenarios, 839 passed, 0 failed, 25 known bugs, 13 fail on the reference too  ->  out/report.md
```

## What it finds, and what it does not

It finds changes of behaviour in the control code: a gain or sign error, a broken filter or speed estimate, an
alignment or index search that no longer works, a target that is dropped, a NaN, an over-current, a Commander reply
that changed. Replayed on old versions, it catches past bugs of the library ([#192](https://github.com/simplefoc/Arduino-FOC/issues/192) NaN at a direction change, [#404](https://github.com/simplefoc/Arduino-FOC/issues/404)
`motion_downsample` target, [#214](https://github.com/simplefoc/Arduino-FOC/issues/214) `Trapezoid_150`, [#118](https://github.com/simplefoc/Arduino-FOC/issues/118) `phase_resistance`, [#110](https://github.com/simplefoc/Arduino-FOC/issues/110) jump at start-up, [#121](https://github.com/simplefoc/Arduino-FOC/issues/121) sensor
not initialised, [#83](https://github.com/simplefoc/Arduino-FOC/issues/83) motor stopping after many turns), and on `master`
the encoder examples fail (index search, fixed in `dev`). On `dev` today it shows, among its known bugs: the sine of a negative
angle is 0 on an ARM processor such as an STM32, so an open loop move to a negative angle does not turn the motor (open PR
[#524](https://github.com/simplefoc/Arduino-FOC/pull/524); right on a PC, seen since the suites are [compiled as for an STM32](docs/phased.md#compiled-as-for-a-board)); current
sense pins A and B swapped are not fixed by the alignment, which then inverts phase A by mistake (open issue [#556](https://github.com/simplefoc/Arduino-FOC/issues/556));
`characteriseMotor()` reading the resistance 39 % high and the inductance 22 % low on a perfect motor (library
formula: R stored as 4/3 of the phase resistance, L about 0.77 x); `_atan2(0, 0)` returning NaN, which stops the sensorless MXLEMMING observer on a perfect current
sense (open PR [#583](https://github.com/simplefoc/Arduino-FOC/pull/583)). In the newer features of `dev`: a refused
current loop auto-tuning bandwidth leaves the motor stuck in "calibrating" (it no longer moves), the auto-tuning
doubles the current I gain when it measures the motor itself, and a torque mode that cannot run (`estimated_current`
without the phase resistance, current modes without a current sense) freezes the last PWM duty cycles instead of
stopping (25 A held in the hub motor). `Commander::run()` keeps the program as long as commands come in without a pause: 1.5 s without
motor control, measured on a real board. In Arduino-FOC-drivers: the angle of the MXLEMMING observer drifts slowly when the motor always
turns the same way (13 degrees after 20 minutes at 7000 rpm with 7 pole pairs). On an STM32 with the motor on TIM2, TIM3 or TIM4, the
measured currents drop to 0 from time to time (seen on a real board too). The whole list, by severity:
[known bugs](https://candas-agent.github.io/Arduino-FOC-sim/bugs/).

It is **not** made for:

- performance and timing (loop time, CPU load): the time taken by `loop()` is a setting of the simulator, not measured;
- MCU-specific code of processors other than the STM32, the ESP32 and the Arduino Uno and Mega (RP2040, SAMD...): their part of `hardware_specific/` (timers, PWM and ADC registers,
  interrupts) is not compiled, the simulated board replaces it. That of the STM32 runs on simulated registers, in the targeted tests `stm32_*`
  and in end-to-end runs with a motor, for the families F1, F4, F7, G4, H7 and L4, without low-side sense F0, F3 and G0 ([docs/stm32.md](docs/stm32.md)). A GD32F130 is simulated the same way, for the versions of the library that have
  GD32 code ([docs/gd32.md](docs/gd32.md)). That of the ESP32, S3, C3 and C6
  too ([docs/esp32.md](docs/esp32.md)), and that of the Uno and Mega in an emulator ([docs/chips.md](docs/chips.md));
- the electrical side of gate drivers and sensors (signal quality on a bus, noise of a real encoder): only the registers and the frames of the chips
  of Arduino-FOC-drivers are played, as in their datasheets;
- compiling for each board and architecture: the workflows of the main library already build its examples for
  every supported platform, so this repository does not do it again;
- absolute numbers: the motors are estimated, so an overshoot of 20 % says little about a real motor. The suite
  compares **library versions on the same simulated motor**.

## What is tested

- **Library examples**, compiled unmodified, on several motors and setpoint profiles (steps, ramps, reversals):
  [tests/examples.yaml](tests/examples.yaml), [matrix](tests/scenarios.yaml)
- **Feature sketches** of this repository, one library feature each (motion_downsample, Trapezoid_150, encoder
  resolution, CalibratedSensor, SmoothingSensor, MXLEMMING, characteriseMotor, stored alignment...):
  [sketches/](sketches)
- **Magnetic sensors** on SPI, I2C (AS5600, AS5048B, MT6701), analog and PWM: the library classes read a simulated
  chip, with the time a reading takes and its own faults (reading not answered, missing pulse, noise):
  [docs/simulated-hardware.md](docs/simulated-hardware.md), [docs/targeted.md](docs/targeted.md)
- **Stepper motors** (`StepperMotor` on `StepperDriver4PWM` and `StepperDriver2PWM`) on a simulated NEMA 17: the
  library examples that carry stepper lines (open loop, velocity, angle, voltage, Commander) are built from the tested
  library version with those lines used instead of the BLDC ones (`derive: stepper`); a 2PWM driver and current
  control on both coils are sketches of this repository. Plus Commander modes and parameters, current sense alignment
  and fault cases (load, disable while running, unplugged coil, supply drop), low-side current sense on the two
  H-bridges, and hybrid steppers (`HybridStepperMotor`: two coils on the three legs of a `BLDCDriver3PWM`):
  [tests/examples.yaml](tests/examples.yaml), [matrix](tests/scenarios.yaml)
- **Edge cases with injected faults** (lost or swapped hall edges, unplugged wire, late loop, current sense wiring,
  sensor start angle): [tests/edge_cases.yaml](tests/edge_cases.yaml)
- **Start-up routines** of `initFOC()` (sensor direction and zero angle, encoder index search, current sense
  alignment), each checked against the simulated motor's true values, on the gimbal, hub and drone motors with
  sweeps of sensor position, index position, start angle and motor values: [tests/calibration.yaml](tests/calibration.yaml)
- **Newer modes of the library**: custom motion control, `angle_nocascade`, `estimated_current`, feed-forward
  (velocity, d current, q voltage), current loop auto-tuning (`FC`): [tests/features.yaml](tests/features.yaml)
- **Phased suite** (`python3 suite/phased.py`): one generic sketch played through the phases of a motor's life
  (current loop tuning, torque, velocity, angle, feed-forward, limits; optional characterisation and fault injection)
  on generated combinations of motor, sensor, driver (three-phase, stepper, hybrid stepper), torque mode, angle mode, modulation and variant (full product
  of the code paths, plus all triples with the variants), with gains computed from the motor values: [docs/phased.md](docs/phased.md)
- **Targeted tests** (`python3 suite/targeted.py`, a few minutes): about 1200 short independent cases, one calibration or
  calculation each: current sense wired in every order and sign with two and three sensors, motor and hall wires in
  every order, encoder index, start angle, Clarke / Park, modulation, PID, filter, extreme values, position and speed
  computed by the sensors, `monitor()` and the Commander's lines, feed-forward, the library's utility examples (`examples/utils`); a case stops as soon as the calibration is wrong: [docs/targeted.md](docs/targeted.md)
- **Low-side current sense** on three phase motors (`LowsideCurrentSense`): the simulated ADC samples in the middle of the PWM
  period and needs the low side to be on long enough; targeted tests of the alignment, of a measuring window that is too short, of the
  first reading after `enable()` and of the top speed, and the end-to-end runs that measure the current played again with it
  (`python3 suite/phased.py --low-side`): [docs/faults.md](docs/faults.md#low-side), [docs/targeted.md](docs/targeted.md)
- **Sensors of Arduino-FOC-drivers at speed**, targeted tests: the sensorless MXLEMMING observer and the `SmoothingSensor` on hall
  sensors, from the start to the top speed of a wheel, an outrunner and a drone motor, both ways, and 20 minutes of turning:
  [docs/targeted.md](docs/targeted.md)
- **The drivers library, chip by chip**, targeted tests: 20 drivers of angle sensors and 4 of gate driver chips, each against the chip of its datasheet, the registers
  through serial port and I2C, telemetry, settings kept in a memory: [docs/targeted.md](docs/targeted.md#driver_sensors)
- **Battery, brake resistor and MOSFET temperatures**, an optional part of the model, off by default: a bus capacitor, a battery with
  its protection board, a brake resistor, the losses and the temperature of each MOSFET, for a scenario of your own:
  [docs/power.md](docs/power.md)
- **6PWM drivers** (`BLDCDriver6PWM`), targeted tests: six simulated transistors, dead time made by the timer or by the
  code, phases switched off; and the library's own STM32 timer code on simulated registers: [docs/targeted.md](docs/targeted.md)
- **Low-side current sense of the STM32**, targeted tests: the library's own files, the drivers of ST and the STM32 Arduino core run on
  simulated timers, ADC, DMA and interrupts, for the F1, F4, F7, G4, H7 and L4 families, with one motor and with two: [docs/stm32.md](docs/stm32.md)
- **Other peripherals of the STM32**, targeted tests: `analogRead()`, interrupts of the pins, inputs of the timers, SPI, I2C, serial port, emergency
  stop and watchdog, with the sensors of the library and of the drivers library that use them: [docs/targeted.md](docs/targeted.md#stm32_analog)
- **A motor on a simulated STM32, end to end** (`python3 suite/phased.py --stm32 all`): 602 runs on six processors and on the B-G431B-ESC1, with
  the library's own STM32 code; 3PWM and 6PWM drivers, steppers, in-line and low-side current sense, every kind of sensor. Played for the pull requests that change
  this code: [docs/stm32.md](docs/stm32.md#with-a-motor-the-end-to-end-scenarios-on-a-simulated-processor)
- **Processor without FPU**: the calculations are always played compiled for one, the three suites on request (`--build stm32-nofpu`):
  [docs/phased.md](docs/phased.md#compiled-as-for-a-board)
- **Size of the programs** (`python3 suite/program_size.py`): flash and RAM of seven small programs on an STM32F103 and an Arduino Uno, compiled with the
  real Arduino cores and compared with `dev`; measured for each pull request: [docs/size.md](docs/size.md)
- **Linear halls, steps and direction, functions of the user** (`LinearHall`, `StepDirListener`, `GenericSensor`, `GenericCurrentSense`),
  a second calibration by command and leaving the open loop, targeted tests: [docs/targeted.md](docs/targeted.md)
- **Braking that raises the bus voltage**: the same wheel on a lab supply, a battery and a brake resistor:
  [tests/edge_cases.yaml](tests/edge_cases.yaml)
- **Commander round-trip**: every motor parameter read, set and read back:
  [commander_params](tests/scenarios.yaml)
- **Random campaign**: seeded scripts of random commands and simulator events: [tests/fuzz.yaml](tests/fuzz.yaml)
- **Long runs**: 16 simulated minutes of turning, `micros()` wrap-around in a 32-bit build:
  [long_run](tests/scenarios.yaml), [micros_wrap](tests/scenarios.yaml)
- **Board and motor variants**: each generated test again with cogging, back-EMF harmonics, wrong motor values, hall
  errors, dead time, a slow MCU, current sense errors, 10 or 16-bit ADC: [tests/variants.yaml](tests/variants.yaml)

## Quick start

Linux or WSL on an x86 computer, with `g++` (C++17), `git` and Python 3 (a few 32-bit tests also need `g++-multilib`):

```
pip install -r requirements.txt       # PyYAML, matplotlib
./run_tests.sh                        # simplefoc/Arduino-FOC@dev, quick series (about 1 min)
./run_tests.sh --lib pull/123 --series full
```

Any branch, pull request, commit, fork or local checkout can be tested: see [docs/adapting.md](docs/adapting.md).

**On GitHub, without installing anything:** the *Simulation suite* workflow has a *Run workflow* button (library,
suite, series, comparison); the report is on the page of the run. The quick series and the targeted tests run on every
push to `main` and `dev`; the full series (long scenarios included) and the phased suite (shared between up to 18
machines, about 15 min) are run by hand from time to time and before a release. All of them run on ARM machines, the
library compiled [as for an STM32](docs/phased.md#compiled-as-for-a-board). The
*Upstream pull requests* workflow makes one table of all the open pull requests of simplefoc/Arduino-FOC: what each one
breaks and fixes compared with `dev`, with a report per pull request, and another one for those of Arduino-FOC-drivers: [docs/pull-requests.md](docs/pull-requests.md).
The library, or a fork, can also call the simulator for each of its own pull requests: [docs/check-each-pr.md](docs/check-each-pr.md).
*Replay a pull request* makes a web page of what one of them changes, dev beside the change: [docs/replays.md](docs/replays.md).

## Documentation

- [Test a pull request](docs/getting-started.md): start here
- [What is covered, and what is not](docs/coverage.md): motors, sensors, processors
- [False alarms](docs/false-alarms.md): how often a change that does nothing fails a test
- [When SimpleFOC publishes a release](docs/simplefoc-releases.md): what to check and adapt
- [The Arduino cores](docs/frameworks.md): the versions the simulated processors use, what to do with a new one
- [What each test does](docs/tests/README.md): every test in simple words
- [Simulated hardware](docs/simulated-hardware.md): the virtual driver, current sense, sensors, clock and motor
- [Perfect board or faults](docs/faults.md): what each test runs on, and every imperfection or fault that can be set, per element
- [Battery, brake resistor and MOSFET temperatures](docs/power.md): optional model of the battery, its protection board, a brake resistor and the heating of the MOSFETs, off by default
- [Writing a scenario](docs/scenarios.md): YAML scenarios, reply checks, injected faults, long runs, random campaign
- [Phased suite](docs/phased.md): the combinations, the phases of a run and what each one must reach
- [Targeted tests](docs/targeted.md): short cases on the calibrations and the calculations, run on their own
- [The simulated GD32F130](docs/gd32.md): the split hoverboard, what works with its Arduino core and what does not
- [The simulated STM32](docs/stm32.md): what is simulated and what is not, the comparison with real chips, the end-to-end runs on it
- [All the open pull requests](docs/pull-requests.md): one table of what they break and fix, on GitHub or on a computer
- [Test each pull request of the library](docs/check-each-pr.md): one small file in its repository, a check and a summary in every pull request
- [Known bugs of the library](https://candas-agent.github.io/Arduino-FOC-sim/bugs/), by severity: reported or not, fixed or not ([docs/known-bugs.yaml](docs/known-bugs.yaml))
- [Replay of a pull request](docs/replays.md): a web page that shows the tests it changes, dev beside the change
- [What does not change from one version to the next](docs/stable.md): options, exit codes, `verdicts.json`, names of the tests
- [Reading the report](docs/report.md): results, known bugs, how a test passes
- [Other library versions, other code](docs/adapting.md): run on any version, a fork, or your own sketch

## Testing the tool

`python3 selftest/run_selftests.py` (workflow on every push to a pull request, without the long parts while it is a draft): the measures on known signals, the motor model against
hand formulas, two identical runs, and deliberately broken copies of the library (PID gain, filter, inverse Park sign,
hall speed, current sense gain, stepper inverse Park sign) that the suite must fail.
The same workflow compares the motor model with other models (`python3 selftest/independent/check.py`, needs ngspice, numpy
and scipy): an ngspice circuit with six switches, their diodes, the motor, the bus capacitor, a brake resistor, the low-side
shunts and the heat path of the MOSFETs gets the same duty cycles, and must give the same currents, speed, bus voltage,
current readings, losses, temperatures and hall edges; cogging, friction, inductances that depend on the angle, magnetic
saturation, eddy currents, the protection board of a battery and stepper motors too. For the switching losses it checks which
MOSFET heats and the order of magnitude ([docs/power.md](docs/power.md)). `pins.py` in the same folder reads the encoder,
hall and magnetic sensors and the current amplifiers from their pins, without the library, and compares them with the
formulas of the data sheets. Every run of the suites also checks that the model neither makes nor loses energy (event
`energy_balance`).
`python3 suite/idle.py <output directory>` finds the tests that test nothing: a motor that never turns, two scenarios with exactly
the same run, a setting that the simulator never reads (accepted ones, with the reason: [tests/idle.yaml](tests/idle.yaml)).
`python3 selftest/test_targeted.py` breaks the library on purpose too, for the targeted tests; `test_upstream_prs.py` and `test_replays.py` check the
table of the pull requests and the replays on made-up results, `test_docs.py` the links of the documentation.

## Layout

```
run_tests.sh      one command: build, run, report
suite/            the three suites (run_suite.py, phased.py, targeted.py), tests that test nothing (idle.py), measures, report, build, library fetch, PR workflow
sim/              simulated hardware (hal.cpp), Arduino API for the PC (arduino/), motor and board model (model/),
                  STM32 timer registers (stm32/), STM32 processor (stm32/board/)
tests/            examples, motors, variants, scenarios, edge cases, random campaign, reference
sketches/         feature, edge-case, phased, targeted and Arduino-FOC-drivers sketches of this repository
replay/           the web page of a replay
selftest/         tests of the tool
docs/             documentation
```

## Possible next steps

What is marked *not played* in the [coverage](docs/coverage.md), and the comparison with real boards. Contributions welcome: an issue or a
pull request with a scenario.

## License

MIT. SimpleFOC is downloaded at run time, not copied here.
