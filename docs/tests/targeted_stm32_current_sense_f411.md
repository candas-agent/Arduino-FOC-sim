# Low-side current sense on the STM32F411

**What is tested.** The library measures the currents of a motor at the right instant of its PWM on a simulated STM32F411, which has a single converter (ADC). Same test as [on the other STM32](targeted_stm32_current_sense.md).

**What must happen.** Each current must be right, read while the low sides conduct, and recent.

[All the tests](README.md)
