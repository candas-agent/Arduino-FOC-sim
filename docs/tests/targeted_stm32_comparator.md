# Emergency stop by the comparators of an STM32G4

**What is tested.** This processor can compare the current of each phase with a limit by itself, and switch the motor off without the program. The library does not use it, a user can set it.

**What must happen.** The outputs must go off as soon as the current of a phase is too high, and stay off until the program allows them again.

[All the tests](README.md)
