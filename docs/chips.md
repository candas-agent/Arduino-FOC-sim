# Other processors: Arduino Uno, Mega, ESP32

Most tests compile the library for a computer or for an ARM processor. These ones run the program of other chips, where numbers are not
calculated the same way, in an emulator. The STM32 have [their own page](stm32.md).

| | Arduino Uno (ATmega328P), Mega (ATmega2560) | ESP32 |
| --- | --- | --- |
| Program | compiled by `avr-gcc` with the options of the Arduino IDE and the Arduino core: the bytes that would be flashed | compiled with the Arduino core of Espressif |
| Emulator | [simavr](https://github.com/buserror/simavr): instructions with their number of cycles, interrupts, ADC, SPI | the QEMU of Espressif: instructions, no duration |
| Timers and PWM | written here, in [sim/chips/avr_runner.cpp](../sim/chips/avr_runner.cpp): simavr has no phase-correct PWM, the mode of these boards | none |
| Motor | the one of the other tests ([sim/model/plant.h](../sim/model/plant.h)), on the pins of the chip | none |
| Numbers | `int` has 16 bits, `double` is a `float`, no FPU | FPU of its own; `int` has 32 bits |

## Arduino Uno and Mega (`avr_numbers`, `avr_clock`, `avr_motor`, `avr_halls`, `avr_current`)

`python3 suite/targeted.py --filter 'avr_*'`, less than a minute. Needs, on Ubuntu 24.04:
`sudo apt-get install gcc-avr avr-libc arduino-core-avr libsimavr-dev libelf-dev`. Without them these cases are left out, with a message.

- The time is that of the chip: with an encoder of 500 pulses and voltage control, one turn of `loopFOC()` and `move()` takes 1.3 ms at 20 rad/s,
  0.6 ms in open loop without a sensor.
- `_timer0` in the name of a case: the PWM is on pins of the timer that `micros()` uses (5 and 6 of an Uno, 4 and 13 of a Mega). The library then
  runs this timer 64 times faster, and `_micros()` divides by 32.
- An Uno has 32 kB: a motor, an encoder and the in-line current sense fill it without a serial port. Its current sense is tested in a
  program of its own (`uno_inline`).
- The sketch sends what it calculates to the computer, which has the exact values ([sim/chips/reference.h](../sim/chips/reference.h)), and asks it to
  check the true motion of the motor.

The PWM on the timer of `micros()` makes the time go back by up to 32 us at each period: the motor still follows, a pause can never end ([known bugs](known-bugs.yaml)).

Not simulated: the noise of the ADC, the dead time and the delays of the driver, the other timer modes and the interrupts of the compare registers,
the 6PWM driver, the I2C sensors, other chips of the family (ATmega32U4, 168).

## ESP32

Two ways, which do not test the same thing:

- The code of the library for its PWM and its ADC, with the simulated motor, on simulated registers: [esp32.md](esp32.md).
- The calculations in the program of the chip (the same sketch as `avr_numbers`, without the magnetic sensors), in the emulator, played by hand on GitHub:
  **Actions**, **ESP32 calculations**, **Run workflow**. On `dev` they are all right (31/12/2026), negative angles included. The emulator has neither the PWM timers
  (MCPWM) nor the ADC as the library uses them, so no motor turns there.
