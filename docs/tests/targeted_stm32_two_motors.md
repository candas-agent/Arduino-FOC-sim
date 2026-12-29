# Two motors on one STM32

**What is tested.** The part of the library written for STM32 processors, with two motors on one processor: two drivers and two current measurements at the same time. It runs on a simulated processor, with its timers and its converters (ADC). At the end two simulated motors turn in opposite directions.

**What must happen.** Both motors must start, each current must be that of the right motor, measured at the right moment, and nothing done with one motor may be seen on the other.

[All the tests](README.md)
