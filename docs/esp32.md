# The simulated ESP32

An ESP32, ESP32-S3, ESP32-C3 or ESP32-C6 at the level of its registers, for the targeted tests `esp32_*` ([targeted.md](targeted.md#esp32_pwm)) and for the end-to-end
runs with a motor. What runs on it is what runs on a real board, unchanged:

- a sketch, compiled for a 32-bit processor;
- the library, with its files of `hardware_specific/esp32`;
- the drivers of Espressif for the two PWM peripherals, MCPWM (motor control) and LEDC, from ESP-IDF 5.5.1, the version of the Arduino core 3.3.
  Only their folders are downloaded, the first time, into `.cache/` ([suite/esp32core.py](../suite/esp32core.py), 13 MB). In this copy each function that
  reaches the registers of the PWM tells the simulator so; nothing else changes.

The Arduino functions (`analogRead()`, `attachInterrupt()`, `SPI`...) and FreeRTOS are imitated, not those of the Arduino core of the ESP32.

| name | processor and flag of the library |
| --- | --- |
| `esp32` | ESP32, motor control PWM (MCPWM) |
| `esp32s3` | ESP32-S3, the same |
| `esp32_softdt` | ESP32, `SIMPLEFOC_ESP32_HW_DEADTIME=false`: the dead time of a 6PWM driver is made by the duty cycles |
| `esp32_ledc` | ESP32, `SIMPLEFOC_ESP32_USELEDC`: the code of the chips without motor control PWM (ESP32-S2, C3), on the registers of the ESP32 |
| `esp32c3` | ESP32-C3: LEDC only, one group of 6 channels and 4 timers; ADC on GPIO0 to 4 |
| `esp32c6` | ESP32-C6: one MCPWM unit, 6 outputs and 3 timers; ADC on GPIO0 to 6 |

## With a motor

`python3 suite/phased.py --stm32 esp32`: the runs chosen for the simulated STM32 ([stm32.md](stm32.md#with-a-motor-the-end-to-end-scenarios-on-a-simulated-processor)),
on this processor: a gimbal motor, a wheel, a drone motor and steppers, with encoder, halls and magnetic sensors, in-line or low-side current sense, 3PWM and
6PWM. About a minute each. `--board esp32` plays all the runs that this processor can play. There is no stored reference for them: add `--no-reference`.

`--stm32 espressif`: 33 of them, on `esp32`, `esp32s3`, `esp32_ledc`, `esp32c3` and `esp32c6` (`espressif` in `tests/phased.yaml`), with a reference (in `tests/reference/stm32.json`). They
are played for each pull request of the library that changes its ESP32 code, or the classes of the drivers, of the current sense and of the sensors that call it.

Runs with the drone motor and an encoder of 2048 pulses leave the limits at 60 rad/s: with a current sense the encoder loses its position there (the case
`low_side_and_encoder` of [`esp32_current`](targeted.md#esp32_current), [known bugs](known-bugs.yaml)).

With `esp32_softdt` and a low-side sense, the library finds no free comparator to choose the instant of the reading (the 6PWM driver takes them all). It says so and reads at the
middle of the period, less accurately: the gimbal motor and the drone motor then leave the limits.

### ESP32-C3 and C6

On these two chips the library reads the currents with `analogRead()`, about 30 us each time (see [below](#what-is-not)).

- **ESP32-C3**: no low-side sense in the library. With the in-line one the motors turn as on the ESP32. A stepper with an encoder of 2048 pulses can lose its
  position at 20 to 30 rad/s, as the pins wait during each reading: seen with 30 us, not with 25.
- **ESP32-C6**: the PWM and the in-line sense are right. The low-side sense is not at 25 kHz, the frequency by default: a reading lasts longer than the low
  side conducts, and no motor passes the alignment of the current sense. `--stm32 esp32c6` shows these failures; `espressif` has no low-side run on this chip, and its 6PWM runs
  have an in-line sense.

## What is simulated

From the reference manuals of Espressif and its header files, not from the library:

- **MCPWM** ([sim/esp32/mcpwm.h](../sim/esp32/mcpwm.h)): two units (one on the C6), timers that count up and down, comparators and actions taken at zero, at the period or at
  once, forced levels, dead time and inversions, interrupts;
- **LEDC** ([sim/esp32/ledc.h](../sim/esp32/ledc.h)): two groups (one on the C3), start and length of the pulse taken at the start of a period, clock divider;
- **ADC** ([sim/esp32/mcu.cpp](../sim/esp32/mcu.cpp)): conversions started in the registers, as the library does, and `analogRead()`; 12 bits. ESP32-C3 and C6: `analogRead()` only, which gives 0 when
  the ADC is already taken by the program that the interrupt stopped, as the driver of Espressif does;
- **interrupts**: one processor core, one priority. An interrupt waits for the end of the one before and of a critical section, and makes the program longer;
- **pins**, with interrupts on the edges, SPI, I2C.

An action on the hardware that is not simulated is an event `mcu_unsupported`, which fails the test.

## What is not

- **The time that the program takes.** The processor (Xtensa, or RISC-V in other chips) is not emulated. Only the waits have a duration, and these estimates,
  not measured on a board: 2.2 us for the entry and the exit of an interrupt, 9 us for a conversion (the value given by the library) with the input sampled 5.5 us after
  its start, 12 us for `analogRead()`. On the ESP32-C3 and C6, 30 us for `analogRead()`, with the input sampled 5 us before its end: a figure given by a user of the
  library for an ESP32-C3 ([forum](https://community.simplefoc.com/t/help-needed-esp32-c2-3-6-analogread-execution-time/7577)); none was found for the C6, taken equal. The low-side sense of the C6
  at 25 kHz would be right with 16 us, and is wrong from 20 us. `analog_read_us` in a scenario changes it. The instant of the current reading in the reports depends on them.
- The faults of the real ADC: its curve, its noise, its range that stops near 3.1 V.
- The second core, the Wi-Fi, the other tasks of FreeRTOS.
- In the PWM: synchronisation of timers, captures, faults, carrier, fades.
- The time of the calculations on the ESP32-C3 and C6, which have no FPU.
- Other chips: ESP32-S2, C2, C5, H2 and P4.
