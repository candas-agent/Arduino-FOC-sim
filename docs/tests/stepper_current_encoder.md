# stepper_current_encoder, stepper_current_lowside

**Setup.** A stepper with an encoder and a current measurement on both coils. The second one can only measure the size of the current, not its direction.

**What is asked.** Small currents in both directions. In some tests the current sensors are swapped or wired the wrong way round.

**What must happen.** The library must correct the wiring, and the current in the motor must be the requested one.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Stepper*: a NEMA 17 on 12 V.

[All the tests](README.md)
