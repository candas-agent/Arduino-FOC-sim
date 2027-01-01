# Low-side current sense on the STM32G474

**What is tested.** The library measures the currents of a motor at the right instant of its PWM on a simulated STM32G474. This processor has more converters (ADC3 to ADC5) and one more timer (TIM20) than the smaller ones of its family: they are tested too.

**What must happen.** Each current must be right, read while the low sides conduct, and recent.

[All the tests](README.md)
