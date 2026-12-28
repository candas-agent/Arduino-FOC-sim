# hybrid_openloop, hybrid_velocity_magnetic, hybrid_current_encoder, hybrid_voltage_limit

**Setup.** A stepper connected to a driver made for three-phase motors. It has no sensor, a magnetic sensor, or an encoder with a current measurement.

**What is asked.** Low speeds or small currents in both directions. The last one asks for a speed that the supply cannot reach.

**What must happen.** The motor must follow its targets; at the limit of the supply, the current must stay steady.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Stepper*: a NEMA 17 on 12 V.

[All the tests](README.md)
