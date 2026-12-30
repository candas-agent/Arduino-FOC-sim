# Emergency stop input of an STM32 timer

**What is tested.** The timer that drives the motor has an input wired to an emergency stop, or to the fault signal of the power stage. It switches the motor off without the program. The library does not use it, a user can set it.

**What must happen.** The outputs must go off at once, even if the program is busy, and stay off until the program allows them again.

[All the tests](README.md)
