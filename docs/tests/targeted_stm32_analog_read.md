# In-line current sense and analogRead() on STM32

**What is tested.** On an STM32, `analogRead()` sets the converter (ADC) up again at each call. The library uses it for the in-line current sense and for analog magnetic sensors, and programs use it for a battery voltage, a temperature or a potentiometer. The test runs it on a simulated processor, alone and next to a low-side current sense.

**What must happen.** Each reading must be right, and must leave the measured currents right.

[All the tests](README.md)
