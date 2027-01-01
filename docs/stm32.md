# The simulated STM32

The GD32F130 has [its own page](gd32.md).

For the end-to-end runs with a motor ([below](#with-a-motor-the-end-to-end-scenarios-on-a-simulated-processor)) and for the targeted tests `stm32_current_sense*` ([docs/targeted.md](targeted.md#stm32_adc)), `stm32_analog_read` ([docs/targeted.md](targeted.md#stm32_analog)), `stm32_sensors`,
`stm32_pwm_input` ([docs/targeted.md](targeted.md#stm32_sensors)), `stm32_bus` ([docs/targeted.md](targeted.md#stm32_bus)), `stm32_serial` ([docs/targeted.md](targeted.md#stm32_serial)), `stm32_break`, `stm32_comparator` ([docs/targeted.md](targeted.md#stm32_break)), `stm32_watchdog` ([docs/targeted.md](targeted.md#stm32_watchdog)) and `stm32_two_motors` ([docs/targeted.md](targeted.md#stm32_two_motors)), the simulated board is not only a motor driver
and sensors: it is an STM32, at the level of its registers. What runs on it is what runs on a real board, unchanged:

- a sketch: driver, `LowsideCurrentSense`, `InlineCurrentSense`, `getPhaseCurrents()`;
- the library, with its files of `hardware_specific/stm32`;
- the drivers of ST (HAL and LL), the pin tables, the timers and the `analogRead()`, `digitalRead()`, `attachInterrupt()`, `pulseIn()`, `SPI`, `Wire` and `HardwareSerial` of the STM32 Arduino core, version 2.7.1 or 3.1.0 ([frameworks.md](frameworks.md)), downloaded the first time
  into `.cache/` ([suite/stm32core.py](../suite/stm32core.py), about 200 MB). In this copy each register becomes an object that tells the
  simulator when it is read or written; nothing else changes, except `Wire.setClock()` (below), the waiting loops of the serial port, and its name (`CoreSerial`, for `Serial` is the output of the tests).

One processor of each family for which the library has its own code: STM32F103RE, F446RE, F746ZG, G431CB, H723ZG, H743ZI and L476RG, and the
B-G431B-ESC1. Five more with fewer tests, for what differs from the first of their family: STM32F103C8 (the Blue Pill: two ADCs, no PC0 to PC5), F405RG, F411RE (one ADC, no TIM8),
G474RE (ADC3 to ADC5, TIM20), and F303RE, a family for which the library has no low-side current sense. Two more for which it only has common code, no low-side current sense: STM32F072RB (Cortex-M0) and G071RB (Cortex-M0+). Each with and without the build flag `SIMPLEFOC_STM32_ADC_INTERRUPT` (not the H743, F072 and G071). With `--build stm32` the code of the STM32F103
is compiled for its Cortex-M3, that of the F072 and G071 for a Cortex-M0+, all without FPU, and that of the others for a Cortex-M4 with FPU.
The programs are 32-bit ones, for the addresses of the peripherals. With `--build stm32` they need a real ARM machine: `qemu-user` puts
the stack of the program at these addresses, and the test then says that they are not free. The other suites do not use any of this.

## What is simulated

[sim/stm32/board/mcu.cpp](../sim/stm32/board/mcu.cpp), written from the reference manuals of ST (RM0008 for the STM32F103, RM0390 F446,
RM0385 F746, RM0440 G4, RM0351 L4, RM0433 H743, RM0091 F072, RM0444 G071) and its header files, not from the library. The F303, F405, F411 and G474: from the header files and the drivers of ST only.

- **timers**: up and centre-aligned counting, prescaler, preloaded registers, repetition counter, update event and `UDIS`, trigger output,
  gated slave, PWM outputs with their dead time, channel 4 as a start of the ADC (not used by the library, see below);
- **ADC**: regular and injected sequences, sampling and conversion times, start by a timer, an injected sequence that interrupts a
  regular one, flags, calibration, 6 to 12 bits (8 to 16 on the H7), reset and clock by the RCC;
- **op-amps** of the STM32G431 (OPAMP1 to 3): input pins, gain, follower, bias on the - input, output inside to the ADC or on a pin,
  clock, limits of 0 and 3.3 V. On the B-G431B-ESC1 the test gives the voltages of the shunts, behind the resistors of the board, and the
  registers written by the library do the rest: a wrong gain, input or output gives a wrong current;
- **DMA** of the ADC results on the STM32G4, and **interrupts** of the ADC and of the DMA;
- **pins** ([io.h](../sim/stm32/board/io.h)): levels given by the test at exact instants, interrupts of the pins (a second edge before the first is
  served is lost), inputs of the timers: capture, counter reset by an input, encoder mode;
- **SPI1 and I2C1/I2C2** as master ([bus.h](../sim/stm32/board/bus.h)): each byte takes its time on the bus, the test answers as the sensor. The I2C has its two
  kinds, F1/F4 and the later one, with its interrupts, a chip that does not answer, and a line held low;
- **USART2** ([serial_port.h](../sim/stm32/board/serial_port.h)): each byte takes its time in both directions, with the interrupts and the byte lost when the one before has not
  been read. The loops of the core that wait for room in its buffer take the time of a waiting loop;
- **emergency stop** ([protect.h](../sim/stm32/board/protect.h)): the break input of TIM1 (pin BKIN) and, on the STM32G4, its comparators against the DAC3 or the internal
  reference, which switch the outputs off without the program;
- **watchdog** (IWDG): the run ends when it resets the processor;
- **priorities of the interrupts**: one of higher priority interrupts another;
- **the clock of the program**: `micros()` depends on an interrupt every millisecond, and goes back by 1 ms when it is held up, as on a board;
- **time taken by the program**: 17 cycles for each access to a register and 24 for the entry in an interrupt. With these, the first
  result is read about 1 us after the start of the interrupt on an STM32G431 at 170 MHz, as counted on the instructions of the compiled code.
  The waiting loops of ST count 11 cycles per turn, an estimate from their instructions.

A register or a function that the code uses and that is not simulated is a failed check (`mcu_unsupported`), never a silent pass.

## Two motors, and the start of the ADC by channel 4

Several timers run at the same time, each starting its own ADC. On the STM32F1 and F4 the trigger output of TIM8 cannot start an injected
sequence, nor can that of TIM3 (F7: TIM3 only): the library, which only uses this output, refuses the motor. The channel 4 of these timers can
(`JEXTSEL`; on the STM32F103 with ADC1 or ADC2, TIM8 also needs the bit `ADCx_ETRGINJ_REMAP` of `AFIO_MAPR`). The simulator has this way
too: the ADC starts on the rising edge of the channel 4, enabled by `CC4E`. A trial of the library with it, on the STM32F103 and F446, passes all the
cases of `stm32_two_motors`. No real chip was measured for the channel 4.

## With a motor: the end-to-end scenarios on a simulated processor

`python3 suite/phased.py --board f103` (or `f446`, `f746`, `g431`, `h723`, `l476`) plays the scenarios of [phased.md](phased.md) with the STM32 code of the library instead of the
generic board: the timer outputs switch the legs of the power stage at the instant of each edge, the currents of the motor come back on the
pins of the ADC, the hall sensors and the encoder on pins with interrupts, the AS5047 on SPI1, the AS5600 on the I2C, the analog output of a
magnetic sensor on another pin of the ADC, its PWM output on a pin with interrupts (`sim/stm32/board/motor_link.h`). PWM on TIM1, or on TIM2 with `--tim2`; `--low-side` works too, `--six-pwm` and `--board esc1`: below. Same motors, faults and sensor errors: the
amplifiers have a gain 0.66 times lower, so that the 3.3 V range of the ADC covers the same currents as the 5 V one of the generic board.

**Steppers**: `StepperDriver4PWM` on the four outputs of TIM1, each one a leg of the two H-bridges; `StepperDriver2PWM` with one output of
TIM1 and two direction pins for each bridge, as on a L298 or a TB6612 (equal direction pins put the coil in short circuit); `HybridStepperMotor` on the
three outputs of a 3PWM driver. In-line current sense or none: no low-side one, no `--tim2`, no dead time, as on the generic board.

**Magnetic sensors**: the I2C runs at the 100 kHz that `Wire.begin()` sets, and `update()` takes about 0.5 ms. The PWM output is timed with `micros()`, by steps of
1 us of the 1087 us of a period. The low-side sense is played with the I2C and PWM ones, not with the analog one: `analogRead()` on the ADC of the low-side sense
gives wrong currents (known bug, `stm32_analog_read`), and `initFOC()` then stops with "Align error!" on the STM32F103.

**6PWM driver** (`--six-pwm`): `BLDCDriver6PWM` on the outputs of TIM1 and their complementary ones. Each transistor follows its own pin, with
the dead time that the registers of the timer give: `dead_zone` of `tests/phased.yaml`, 0.8 us as by default in the library, 0.2 us on the
drone motor. Both transistors of a leg on at once, or one switched on less than 40 ns after the other
one was switched off (`dead_min`), fail the run: events `shoot_through` and `short_dead_time`. The motor alone would not show it. `--six-pwm software`: six independent outputs, of TIM1 and a second timer, the dead
time made by the duty cycles that the library writes. What this dead time makes impossible is left out, as in the variant `dead_time`: voltage mode on
the hub and drone motors, `estimated_current`.

**B-G431B-ESC1** (`--board esc1`): the six outputs of the board, its three shunts and their resistors on the op-amps of the processor, hall sensors or an encoder on its
three pins. The current goes from the shunt to the program through the registers that the library has set: gain, inputs, outputs, ADC and
DMA. One step of the ADC is 29 mA there, and `dev` finds the zero 1.25 steps off (open PR #604). On a motor aligned with less than 0.4 A,
the current sense alignment then does not find one current twice the two others, and `initFOC()` fails ("all currents same
magnitude"); with that PR it passes. The scenarios align with 0.8 A at least.

**STM32F072 and G071** (`--board f072`, `--stm32 g071`): the same scenarios without the low-side ones, on fixed limits only: they have no reference and are not played for the
pull requests. `analogRead()` of three currents takes 173 us on the F072 and 745 us on the G071, with the settings of the Arduino core.
On `dev`, 8 of the 98 scenarios leave the limits, none for a defect of the code of these processors. The loop lasts up to 0.76 ms on the G071: too slow for the current control of the drone motor and of an open loop stepper
(an STM32F103 slowed down to the same time fails too). Two hall wires swapped, and the PWM sensor on the stepper: as on the other processors.

**STM32F103C8, F405, F411, G474 and F303** (`--stm32 f405`...): the 97 scenarios of the other processors (49 on the F303, without low-side sense), by name only: no reference, not played for the
pull requests. Each of them was played once, on one of the five (01/01/2027, `dev`): 86 pass, 5 show a known bug, 6 leave a fixed limit, each of these at the same step on at least
one of the six processors above. The library itself does not compile for the F303, as for the F0 and G0 (issue 539; open PR #585 cures it): the
tests are played without the file `stm32_adc_utils.cpp`, which only serves the low-side sense.

**Sensorless with 6PWM**: `MXLEMMINGObserverSensor` works with the voltage that was asked, not with what the dead time leaves of it. The speed loop holds only where the
back-emf is well above that loss. Low-side sense, `foc_current`, `SpaceVectorPWM`, 25 kHz, slowest speed of the run, STM32F103:

| motor | dead time | holds | does not hold |
|---|---|---|---|
| hub, 26 V | 0.8 us (default of the library) | 4.5 rad/s | 3 rad/s |
| hub, 26 V | 0.4 us | 3 rad/s | 1.5 rad/s |
| gimbal, 12 V | 0.8 us | 10 rad/s | 5 rad/s |
| gimbal, 12 V | 0.2 us | 5 rad/s | not looked for |
| drone, 16 V | 0.8 us | not looked for | 90 rad/s |

With a 3PWM driver and no dead time the hub holds 1.5 rad/s. With the loss taken off the voltage in the observer (a trial, with the sign of each phase current), the hub
holds 1.5 rad/s with 0.8 us too: the dead time is the whole cause. The scenarios with an observer and 6PWM therefore multiply the speeds of the motor until the back-emf of a phase is
2.5 times the loss at the lowest one (`faster()` in [suite/phased.py](../suite/phased.py)): hub 6 rad/s, gimbal 15, drone 90 with its 0.2 us.

**Faults** (`faults_low_side`, `faults_inline`, `faults_six_pwm` and `faults_esc1` in `tests/phased.yaml`): the ones of [`--special`](phased.md#special), on the pins of
the processor. `loop()` blocked for 20 ms: the timers keep the last duty cycles, the interrupts of the sensors go on. Load step. A hall wire broken while
turning: the pin goes high through its pull-up, with its interrupt. The current sense of phase A wired backwards, or two hall wires swapped, from power-up.

**Played for the pull requests that change the STM32 code**: 97 of these scenarios on each processor (`stm32` in `tests/phased.yaml`, `phased.py --stm32`): 50 with a three phase motor on a 3PWM driver,
9 with a 6PWM driver, 10 with a stepper, 9 with an I2C, analog or PWM sensor and 19 with a fault; 4 more with the software 6PWM on the STM32F103 and 16 on the B-G431B-ESC1 (5 with a fault), with their own
reference, `tests/reference/stm32.json`. A change of one family (`stm32_boards` in `tests/paths.yaml`) plays them on its processor, a change of the
common code shares them between the processors: [pull-requests.md](pull-requests.md).

What it shows on `dev` on the STM32F103 at 64 MHz, on 52 low-side and 52 inline scenarios of the gimbal, hub and drone motors (30/12/2026): the same behaviour as the generic
board, plus the limits of the processor and the known defects of its code.

- **The references of the generic board do not fit**: 45 of 52 and 37 of 52 scenarios leave them. `--board` alone: judge a change against `dev` played on the same
  board (`--save-reference`, `--reference`), or on the fixed limits only (`--no-reference`). `--stm32` has its reference.
- The PWM has 1280 steps, 12.5 mV on the drone motor at 16 V: 0.2 A in its 0.06 Ohm. The generic board has no steps.
- `analogRead()` gives 10 bits: the inline currents have steps four times larger than on the generic board (its variant `adc_10bit`).
- Zero of the current wrong by one step (open PR #604): 88 speed ripples out of their limits, 9 with that PR.
- Three amplifiers, one of them inverted (`esc1/drone-encoder-...-cs_a_inverted-none`): the error of the zero no longer cancels between the phases, and the
  steps of the current depend on it. They are not compared with `dev`, only judged on the fixed limits: the right zero (open PR #604) looked like a defect there.
- PWM on TIM2: no motor starts, `initFOC()` finds a current of 0 (open PR #594). With that PR one of three scenarios is still refused, and
  another one has an overcurrent of 25 A: the lost start of the ADC. Both are right once this is corrected too.
- Software 6PWM with a low-side sense on the STM32F103, on TIM1 and TIM8: `current_sense.init()` must refuse, for no timer can start the ADC. It reads
  the memory after its list of timers instead, and can stop the program (`stm32_current_sense_six_pwm`). The software 6PWM scenarios use the in-line sense.
- Hybrid stepper with its current sensors on the legs B and C: `initFOC()` exchanges the currents A and B, and `foc_current` does not reach its target. On the generic
  board only with noise; here always, for the zero of the current is never exact.
- A stepper has 50 pole pairs: one step of 1006 of the analog sensor is 0.31 electrical rad, one step of 1 us of the PWM one 0.3. The zero angle found is off by up to as much,
  and a held rotor gets a current that moves around its target: 0.25 to 0.32 A for 0.3 A asked. The PWM sensor on the stepper leaves the limits for this on four processors of six.
- Left out: the low-side sense of a stepper, the loss of a sensor other than a hall sensor, ADCs of 10 and 16 bits.
- Four to five times slower than the generic board: 0.8 to 1 s of computation per simulated second, 10 to 70 s per scenario. Thirteen scenarios are played by the self-tests.
- `info.txt` gives the mean time taken by `loop()` (`loop_taken_us`): computation time of the settings, plus the registers and the interrupts.
  An encoder edge that comes while the interrupt of the one before is still waiting is reported (`mcu_edges_lost`).

## What is not

- 6PWM: the current of the body diodes through the shunts during the dead time is left out: the ADC never reads at that moment, unless the low side is on for less than about 1 us.
- The other STM32 families (the library has no low-side current sense for them), the timers 14 to 17 of the F0 and G0, the DMA other than on the STM32G4, the motor in most of the targeted tests (the currents are given), the noise and the accuracy of the ADC, the offset,
  the settling and the speed of the amplifiers. Op-amps with their feedback outside the processor, behind the DAC, or switched by a timer.
- The other serial ports, the low-power one, USB, DMA and the FIFO; two ends with different speeds. The code that writes the numbers as text takes no time here:
  0.06 ms for one on a GD32F103.
- The second break input, its filters and its interrupt; the blanking and the delay of the comparators (tens of ns); the window watchdog; the error of the clock of the
  watchdog, up to 50 % on an STM32F1.
- SPI with other than 8 bits, as a slave or by DMA; I2C as a slave, clock stretching by the sensor. The rise time of the I2C lines, which
  depends on the pull-up resistors, slows a real bus a little more.
- In the downloaded copy, `Wire.setClock()` before `Wire.begin()` returns at once instead of dividing by 0. On the processors simulated here the division gives 0; on a PC it stops the program.
- The filters of the timer inputs, and the few clock cycles that an edge takes to get through.
- The code between two accesses to a register is free. The interrupts of the pins are shorter than on a board (function calls, search of the
  pin): the highest speed of an encoder cannot be read from these tests.
- The exact time of each instruction: a defect that needs two events within a few cycles can be missed.
- The time counted is that of a Cortex-M4 (G4). The F7 and H7 (Cortex-M7) may be faster or slower: on them, a defect that depends on the
  length of an interrupt is only a warning.
- On the STM32H72x and H73x, ADC3 is taken to have the same divider by 2 of its clock as ADC1 and ADC2; no document read says it.

## Checked on real chips

A program without SimpleFOC, which only uses the registers, measured the timer and the ADC on an STM32G431 (B-G431B-ESC1) and on a
GD32F103 (a copy of the STM32F103), then ran unchanged on the simulator. No STM32F103 made by ST was measured, and no
STM32F4, F7, H7 or L4: what the tests say of these four families was seen on the simulator only.

| What | Simulator against the chips |
| --- | --- |
| Which end of the count starts the ADC, repetition counter 0 to 3 | the same |
| Repetition counter while `UDIS` holds the updates back during 0 to 5 ends of the count (the manuals do not say it) | the same, 18 cases |
| A new repetition counter is used from the next update; `UG` sets the count to 0 and starts the ADC | the same |
| A start of the ADC during a sequence is lost | the same |
| An injected sequence stops a regular conversion, which starts again from its beginning; flags after it | the same |
| Time of each conversion, 3 sampling times | the same within about 10 cycles of the processor |
| Instant when the input is read (STM32G431 only) | end of the sampling time, within about 15 cycles |
| Start of the interrupt after a conversion | within about 45 cycles |
| A stopped centre-aligned timer: the count can be written, its direction cannot | the simulator was wrong for the direction, corrected |
| Count written at its top (or at 0 after counting down), then started | GD32F103: this end of the count comes at once, not one slope later. Not simulated; same starts of the ADC with the library |

The op-amps were not measured in that program. Measured before on a B-G431B-ESC1: 2.04 V without current (2.06 V on the simulator, with
the values of the resistors), a gain of 16.02 for 16 programmed (OPAMP1, driven by the DAC), and a zero found by the library off by -1.1 to
-1.3 steps of the ADC (-1.25 on the simulator).

Three duty cycles written by the library hold the updates back during 95 to 245 cycles on the STM32G431, depending on what is in
the cache of its flash memory; the simulator always takes 85. A defect of this kind is then up to 3 times more frequent on a board.

## Adding a board

An entry in `BOARDS` of `suite/stm32core.py` (family, variant folder, defines, files of the HAL). Another family also needs its
ADC in `mcu.cpp`: registers, trigger numbers, channels.
