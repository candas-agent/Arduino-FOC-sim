# Low-side current sense on STM32, 6PWM without a timer for the ADC

**What is tested.** A motor driver with six signals on two timers. The current must be measured at a precise moment, which one of the timers must signal. Neither can do it here: one already starts the other, and the second has no link to the converter (ADC).

**What must happen.** The library must refuse this set of pins and say so. It must not stop the program.

[All the tests](README.md)
