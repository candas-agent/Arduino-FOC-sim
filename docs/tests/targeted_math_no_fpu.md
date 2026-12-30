# Calculations, processor without FPU

**What is tested.** The same calculations as in [Calculations](targeted_math.md), on a processor that cannot calculate with decimal numbers by itself (no FPU, for example the STM32F103). The library may have other code for these processors.

**What must happen.** Each result must match the exact formula, as on the other processors.

[All the tests](README.md)
