# PWM of the ESP32 made by the LEDC peripheral

**What is tested.** Some chips of the family have no PWM made for motors: the library then uses the one made for LEDs. The test uses it on a simulated ESP32.

**What must happen.** The same as with the motor PWM: right frequency and duty cycle for each motor, whatever the others do.

[All the tests](README.md)
