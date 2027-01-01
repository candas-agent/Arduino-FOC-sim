# Current sense of the ESP32-C6

**What is tested.** The in-line and the low-side current senses on a simulated ESP32-C6, at several PWM frequencies, next to another analog pin or to an encoder. Reading a current takes about 30 us on this kind of chip: a figure given by a user for the ESP32-C3, not measured on a C6.

**What must happen.** The currents must be right, and the encoder must not lose its position.

[All the tests](README.md)
