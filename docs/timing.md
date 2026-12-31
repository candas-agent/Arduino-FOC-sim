# Computing time

A change of the library can be right and make every loop longer: on a processor without FPU, `loopFOC()` already takes about 170 µs, and
its time limits the speed of the motor and the quality of the current. The three suites do not see it.
`suite/timing.py` measures the time of the calculations without a board, and compares a version with `dev`.

```
pip install -r requirements.txt -r requirements-timing.txt
python3 suite/timing.py                      # simplefoc/Arduino-FOC@dev
python3 suite/timing.py --lib pull/123       # a pull request, compared with dev
```

About 30 seconds, on Linux. The compiler (230 MB) is downloaded the first time; to use another one, give the path of its
`arm-none-eabi-g++` in `ARM_NONE_CXX`. Report: `out/timing/report.md`.
[The table of the pull requests](pull-requests.md) and [the check of a pull request](check-each-pr.md) show it too. A slower version does
not make a check red: it can be the price of a repair.

## How

The library and the program [sketches/timing](../sketches/timing/timing.ino) are compiled for the real processor, with the compiler and the options
of the STM32 Arduino core. An emulator ([unicorn](https://www.unicorn-engine.org/)) runs the instructions, and
[suite/cortexm.py](../suite/cortexm.py) adds the cycles that ARM gives for each of them. The same program always gives the same number, to the cycle.

| | F103 | G431 |
|---|---|---|
| processor | Cortex-M3, no FPU, 64 MHz | Cortex-M4 with FPU, 170 MHz |
| flash | no wait, as on a GD32F103 | 8 cycles of wait and a small cache, as the STM32 core sets it |
| a change counts from | 1 % | 4 % |

Smaller changes are shown, but not in bold and not in the verdict. Linking the files of `dev` in another order changes nothing on the
F103, and up to 4 % on the G431: other parts of the program are then in the cache of the flash. A change below 0.1 µs does not count either.

## What is measured

The mean of 64 loops of `loopFOC()` or `move()`, with a motor that turns at 50 rad/s, one way then the other:

- `loopFOC()` in the four torque modes; with sine, space vector and trapezoidal modulation; with two or three current sensors, in-line or
  low-side; with a hall sensor, an encoder and a sensor whose angle is ready; with a 3PWM and a 6PWM driver; on a stepper and a hybrid stepper;
- `move()` in torque, velocity, both angle modes and both open loops;
- the interrupts of a hall sensor and of an encoder, and `Commander::run()` when nothing is received.

The size of the program is given too. It holds more than a usual sketch (three motors, every sense): only its change means something.

## What is not

- **The registers**: the writing of the PWM, the reading of the ADC, the bus of a sensor (SPI, I2C). These files of each processor are replaced
  by a write or a read in memory. On a B-G431B-ESC1, the timer registers alone take about 10 % of `loopFOC()`.
- **The interrupts** that stop the loop.
- **An STM32F103**: its flash makes it wait, and `loopFOC()` takes about 1.5 times as long as on the GD32F103.
- Processors other than these two (ESP32, AVR, Cortex-M0, M7), and the sensors of Arduino-FOC-drivers.

## Compared with real boards

Times measured before with the cycle counter of the boards, on `dev` `ae7b3add`; the same test programs were run in the emulator. No number of the emulator was adjusted to them.

GD32F103, 64 MHz, in cycles:

| | board | emulator | |
|---|---:|---:|---:|
| `loopFOC()`, voltage | 4531 | 4598 | +1.5 % |
| `loopFOC()`, estimated_current | 6080 | 6158 | +1.3 % |
| `loopFOC()`, dc_current | 9005 | 9100 | +1.1 % |
| `loopFOC()`, foc_current | 10720 | 10798 | +0.7 % |
| `move()`, velocity | 3507 | 3532 | +0.7 % |
| interrupt of a hall sensor | 230 | 203 | -12 % |

The change made by a lighter version of the library, on the same board:

| | board | emulator |
|---|---:|---:|
| `loopFOC()`, voltage | -10.7 % | -11.5 % |
| `loopFOC()`, estimated_current | -7.6 % | -8.2 % |
| `loopFOC()`, dc_current | -5.8 % | -6.4 % |
| `loopFOC()`, foc_current | -12.5 % | -12.5 % |
| `move()`, velocity | -5.9 % | -6.3 % |

B-G431B-ESC1, 170 MHz, in cycles (another test program):

| | board | emulator | |
|---|---:|---:|---:|
| `loopFOC()`, voltage | 2208 | 2035 | -8 % |
| `loopFOC()`, dc_current | 4121 | 3954 | -4 % |
| `loopFOC()`, foc_current | 4367 | 4166 | -5 % |

The G431 is less exact: the cache of its flash is a simple model, and the reads of the sine table are not in it.
