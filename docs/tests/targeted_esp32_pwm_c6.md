# PWM of the ESP32-C6

**What is tested.** This chip has one PWM unit made for motors, with 6 outputs. The test starts one or two motors on a simulated ESP32-C6.

**What must happen.** Right frequency, duty cycle and dead time. Two motors with two different frequencies must be refused: the chip cannot do it.

[All the tests](README.md)
