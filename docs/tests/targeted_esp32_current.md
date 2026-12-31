# Current sense of the ESP32 and ESP32-S3

**What is tested.** The two ways to measure the currents, on a simulated ESP32 and ESP32-S3: in-line, read when the program asks, and low-side, read by an interrupt in each PWM period. One or two motors, other analog pins read in between, an encoder that turns meanwhile.

**What must happen.** Each phase must be read at a moment when its current can be seen, and give the right value. The encoder must not lose its position.

[All the tests](README.md)
