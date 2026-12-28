# startup_gimbal_encoder, startup_hub_encoder, startup_drone_encoder

**Setup.** An encoder with an index mark, on the small, hub or drone motor.

**What is asked.** The index mark is put at several places of the turn, the rotor starts at several angles, and the encoder is also mounted the other way round.

**What must happen.** The motor must stop its search at the index mark, and find the true position and direction.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Hub motor*: a hoverboard wheel on 26 V. *Drone motor*: a small fast motor on 16 V.

[All the tests](README.md)
