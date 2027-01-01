# Current sense of the ESP32-C3

**What is tested.** The current sensors in line with the motor wires, on a simulated ESP32-C3, also with one of them on a pin of its second ADC.

**What must happen.** The currents must be right, or the library must say that the pin cannot be used. It has no low-side current sense for this chip: it must refuse it.

[All the tests](README.md)
