# Low-side current sense on STM32

**What is tested.** The part of the library written for STM32 processors that measures the motor currents. It runs on a simulated processor, with its timers and its converter (ADC).

**What must happen.** Each current must be measured at the right moment, given to the right phase, and stay up to date, on every timer the library accepts. Reading another pin in between must change nothing.

[All the tests](README.md)
