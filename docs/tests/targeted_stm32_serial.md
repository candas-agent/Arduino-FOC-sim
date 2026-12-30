# Serial port of an STM32

**What is tested.** Commands sent to the motor and values printed by the program take time on the serial cable. A simulated STM32 processor sends and receives them at their real speed, while a stand-in for the motor control runs.

**What must happen.** Nothing may be lost, and the program must always come back quickly to the control of the motor, even when commands arrive without a pause.

[All the tests](README.md)
