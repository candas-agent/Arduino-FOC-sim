# Watchdog of an STM32

**What is tested.** A watchdog restarts the processor when the program is stuck. It runs here next to the control of a motor.

**What must happen.** It must do nothing while the motor is controlled, and restart the processor in time when the program stops.

[All the tests](README.md)
