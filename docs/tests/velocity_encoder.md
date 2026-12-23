# velocity_encoder

**Setup.** An encoder with 8192 lines per turn and an index mark, on the small motor.

**What is asked.** Speeds from 2 to 30 rad/s in both directions, sudden or gradual, then a stop. Other tests put the index mark elsewhere, or mount the encoder the other way round.

**What must happen.** At start-up the motor must find the index mark and the right direction. It must then hold each speed.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Small motor*: a gimbal motor on 12 V, with a bare rotor or with a load.

[All the tests](README.md)
