# From start-up to the limits, on a simulated STM32

**What is tested.** The same steps as the end-to-end tests, on 50 combinations of motor, sensor and settings. The usual tests use a
simulated board without a brand. Here the library runs its own code for the STM32: its timers make the voltage, its ADC reads the
current, its interrupts read the sensor.

**What must happen.** The motor must do as well as with the `dev` version on the same processor. A processor has limits of its own: the
voltage and the current move by small steps.

These tests are played only for the changes of the STM32 code. A change for one family is played on a processor of this family. A change of the code
that all the families share, or of the current sense that uses it, is played on the six processors, 8 or 9 combinations on each.

[All the tests](README.md)
