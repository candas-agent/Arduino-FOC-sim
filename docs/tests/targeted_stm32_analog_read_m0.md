# In-line current sense on STM32F0 and G0

**What is tested.** The current sense that reads the converter (ADC) with `analogRead()`, on two simulated small processors, an STM32F072 and an STM32G071. The library has no low-side current sense for them.

**What must happen.** The measured currents must be right, and a low-side current sense must be refused.

[All the tests](README.md)
