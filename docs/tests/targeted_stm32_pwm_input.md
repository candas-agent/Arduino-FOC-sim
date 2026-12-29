# PWM sensors measured by a timer of an STM32

**What is tested.** Some magnetic sensors give their angle as the length of a pulse. On an STM32, the drivers library lets a timer of the processor measure it, without stopping the program.

**What must happen.** The angle must be right for every length of pulse, at the frequency given by the user, and stay near zero when a pulse is a little too short.

[All the tests](README.md)
