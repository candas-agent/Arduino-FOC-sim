# Current sense, hybrid stepper, 3 sensors / Current sense, hybrid stepper, 2 sensors

**What is tested.** A stepper connected to a three-phase driver, with three or two current sensors, wired in every order and every direction.

**What must happen.** At start-up the library must find how they are really connected. Each reading must then be the true current, and the motor must get the requested current.

[All the tests](README.md)
