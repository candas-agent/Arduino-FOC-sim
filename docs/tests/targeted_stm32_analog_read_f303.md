# In-line current sense on an STM32F303

**What is tested.** The current sense that reads the converter (ADC) with `analogRead()`, for one and two motors, on a simulated STM32F303. The library has no low-side current sense for this family.

**What must happen.** The measured currents must be right, and a low-side current sense must be refused.

[All the tests](README.md)
