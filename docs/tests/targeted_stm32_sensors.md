# Position sensors with interrupts on STM32

**What is tested.** Encoder, hall and PWM sensors, read by a simulated STM32 processor with its real interrupts, one of them also while the motor currents are measured. The drivers library can also let a timer of the processor count the encoder alone.

**What must happen.** Position and speed must follow the signals in both directions, slow and fast, without losing any.

[All the tests](README.md)
