# In-line current sense on the STM32F103C8, F405, F411 and G474

**What is tested.** The current sense that reads the converter (ADC) with `analogRead()`, and a low-side current sense next to another analog pin, on four more simulated processors.

**What must happen.** The measured currents and the voltage of the other pin must be right.

[All the tests](README.md)
