# Tuning the current control

This is one step of the end-to-end tests, which play the whole life of a motor.

**What happens.** The library computes the settings of its current control, then a current is requested with the rotor held.

**What must happen.** The settings must match the textbook formula, and the current must reach its target.

[All the tests](README.md)
