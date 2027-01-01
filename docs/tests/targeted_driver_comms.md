# Registers, telemetry and settings of the drivers library

**What is tested.** Reading and changing the values of the motor from a computer or another board, in text, in binary and through I2C. Values sent regularly. Settings kept in a memory when the power is off.

**What must happen.** Each value must arrive in the right variable, and the answer must be right and complete. Stopping the motor must stop it. The settings must come back as they were.

[All the tests](README.md)
