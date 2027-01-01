# Size of the programs

`suite/program_size.py` says how much flash and RAM a version of the library takes on a board, compared with `dev`. Small programs
([sketches/size](../sketches/size)) are compiled with the real Arduino core and compiler of the board. Nothing is
simulated here, and nothing runs: these are the bytes that would be written in the board.

```
python3 suite/program_size.py --lib dev+pull/123             # a pull request merged into dev
python3 suite/program_size.py --lib someone/Arduino-FOC@my-branch
python3 suite/program_size.py --lib ../Arduino-FOC --against master
```

The report is `out/size/report.md`. The first time takes a few minutes (230 MB of compiler to download), then a few seconds with `ccache`. Linux only;
the Uno needs `sudo apt-get install gcc-avr avr-libc arduino-core-avr`.

It is measured for every pull request that changes `src/`: a column of the [table](pull-requests.md), a part of its report, and a line of the
comment of [the check of each pull request](check-each-pr.md). It never makes a check red: a repair or a new function can cost some bytes.

## What is compiled

| Program | F103 | Uno |
|---|---|---|
| open loop: a motor without sensor | yes | yes |
| encoder, speed | yes | yes |
| encoder, position, `Commander` and monitoring | yes | yes |
| Hall sensors, control of the current with an in-line sense, `Commander` | yes | yes |
| Hall sensors, control of the current with a low-side sense, 6PWM driver | yes | no such code in the library |
| stepper on a 4PWM driver, I2C sensor | yes | yes |
| hybrid stepper on a 3PWM driver, SPI sensor | yes | yes |

- **F103**: generic STM32F103RC, STM32 Arduino core 2.7.1 and its compiler (GCC 12.2).
  Linked as PlatformIO does: the `Wire` and `SPI` libraries are in the program only if something refers to them. The Arduino IDE always
  links them on this core. Both give the same size with `dev`, which refers to them in every program; a change that no longer does gains up to 4.8 kB with
  PlatformIO only.
- **Uno**: ATmega328P, Arduino AVR core 1.8.6, GCC 7.3. Linked as the Arduino IDE does.

## Reading it

- The table gives the smallest and the largest change of the programs of a board: *+0 to +88* means that one program at least did not change and
  that another one takes 88 bytes more.
- The same code gives the same size, to the byte. A change of 8 bytes or less on the F103 can come from the order of the files only.
- *(too big)*: more than the 32256 bytes of an Uno. The size is measured all the same, and the table says when a program *no longer fits*.
- The RAM is the one of the variables, known when the program is compiled. The stack and `malloc()` come on top of it.
- *Same* means that nothing changes in these programs: code for an ESP32 or an RP2040, or a function that none of them calls, is not seen here.
- Another core, compiler or board gives other numbers. The change is what to look at, more than the total.
