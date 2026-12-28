# smoothing_hall

**Setup.** Hall sensors with the `SmoothingSensor` of the drivers library, which fills in the position between two edges.

**What is asked.** Speeds of 5, 20 and -10 rad/s; then the smoothing is switched off and on while turning.

**What must happen.** The motor must hold each speed, with no jump at the switch.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

[All the tests](README.md)
