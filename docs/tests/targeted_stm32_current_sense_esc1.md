# Low-side current sense on the B-G431B-ESC1

**What is tested.** This board of ST has its own code in the library to measure the motor currents. It runs on a simulated processor, with its built-in amplifiers.

**What must happen.** Each current must have the right size and sign, be measured at the right moment, given to the right phase, and stay up to date. Reading the battery or the potentiometer in between must change nothing.

[All the tests](README.md)
