# velocity_hall

**Setup.** Three hall sensors, on the small motor.

**What is asked.** Speeds from 2 to 30 rad/s in both directions, sudden or gradual, then a stop.

**What must happen.** The motor must hold each speed, although hall sensors only give a rough position.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Small motor*: a gimbal motor on 12 V, with a bare rotor or with a load.

[All the tests](README.md)
