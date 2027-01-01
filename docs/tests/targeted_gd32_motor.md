# PWM and low-side current sense of a GD32F130

**What is tested.** The GD32 code of the library for a driver with six signals and for the current sense, on a simulated GD32F130, the processor of many split hoverboards ([more](../gd32.md)). Only played with a version of the library that has this code.

**What must happen.** The six outputs must have the right pulses and dead time, the currents must be right, and so must another pin read in between.

[All the tests](README.md)
