# PWM of the ESP32 and ESP32-S3

**What is tested.** The library's own code for the PWM of an ESP32 and an ESP32-S3, with the drivers of Espressif, runs on a simulated chip. One to four motors start one after the other, with 1 to 6 outputs each.

**What must happen.** Each pin must have the frequency and the duty cycle asked, the phases of a motor must be in step, and the start of a motor must change nothing for the others. With six outputs, the two sides of a phase are never on together.

[All the tests](README.md)
