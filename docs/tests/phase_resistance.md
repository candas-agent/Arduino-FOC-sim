# phase_resistance

**Setup.** Hall sensors and no current measurement; the resistance of the motor is given in the sketch.

**What is asked.** Speeds up to 30 rad/s in both directions.

**What must happen.** The motor must hold each speed: the sketch then thinks in amps, and the library must turn them into the right voltage.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

[All the tests](README.md)
