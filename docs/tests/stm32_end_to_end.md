# From start-up to the limits, on a simulated STM32

**What is tested.** The same steps as the end-to-end tests, on 111 combinations of motor, sensor, motor driver and settings. The usual tests use a
simulated board without a brand. Here the library runs its own code for the STM32: its timers make the voltage, its ADC reads the
current, its interrupts read the sensor. Some of them drive the six transistors one by one (6PWM), some turn a stepper motor (NEMA 17) on two
H-bridges or on a three phase driver, some read a magnetic sensor by I2C, by its analog output or by its PWM output, some have a fault (a blocked program, a load step, a
broken or exchanged wire), and thirteen are played on a complete board, the
B-G431B-ESC1, with its own current sensors.

**What must happen.** The motor must do as well as with the `dev` version on the same processor. A processor has limits of its own: the
voltage and the current move by small steps.

Thirty-three more combinations are played the same way with the library's own code for the ESP32, on a [simulated ESP32, S3, C3 or C6](../esp32.md): its motor PWM or its LED PWM,
its ADC, its interrupts.

These tests are played only for the changes of the STM32 or ESP32 code. A change for one family is played on a processor of this family. A change of the code
that all the families share, or of the current sense that uses it, is played on all of them, about 16 combinations on each.

[All the tests](README.md)
