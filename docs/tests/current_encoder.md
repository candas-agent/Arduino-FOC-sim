# current_encoder

**Setup.** An encoder and a current measurement, on the small motor with a load.

**What is asked.** Small currents in both directions, then 0. Other tests start with the rotor elsewhere, or the encoder mounted the other way round.

**What must happen.** The current in the motor must be the requested one, and the start-up must find the right position and direction.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Small motor*: a gimbal motor on 12 V, with a bare rotor or with a load.

[All the tests](README.md)
