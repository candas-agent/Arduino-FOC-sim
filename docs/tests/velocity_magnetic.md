# velocity_magnetic

**Setup.** A magnetic sensor read over SPI, on the small motor with three different rotors.

**What is asked.** Speeds from 2 to 30 rad/s in both directions, sudden or gradual, then a stop.

**What must happen.** The motor must hold each speed.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Small motor*: a gimbal motor on 12 V, with a bare rotor or with a load.

[All the tests](README.md)
