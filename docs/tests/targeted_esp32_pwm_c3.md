# PWM of the ESP32-C3

**What is tested.** This small chip has no PWM made for motors: the library uses the one made for LEDs, with 6 channels. The test starts one or two motors on a simulated ESP32-C3.

**What must happen.** Each motor has the right frequency and duty cycle, whatever the other one does. A motor that fits in the 6 channels is accepted.

[All the tests](README.md)
