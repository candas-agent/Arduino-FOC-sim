# Low-side current sense on the STM32F103C8 and F405

**What is tested.** The library measures the currents of a motor at the right instant of its PWM, on two more simulated processors: an STM32F103C8 (the Blue Pill) and an STM32F405. Same test as [on the other STM32](targeted_stm32_current_sense.md).

**What must happen.** Each current must be right, read while the low sides conduct, and recent.

[All the tests](README.md)
