# Low-side current sense on the STM32H743

**What is tested.** The same code as in the [test on the other STM32](targeted_stm32_current_sense.md), on an STM32H743. This processor has another converter (ADC3) than the other STM32H7 tested.

**What must happen.** The library must compile, and each current must be measured at the right moment, given to the right phase, and stay up to date.

[All the tests](README.md)
