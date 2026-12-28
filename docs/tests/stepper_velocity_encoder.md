# stepper_velocity_encoder, stepper_velocity_magnetic, stepper_velocity_magnetic_2pwm

**Setup.** A stepper with a load, with an encoder or a magnetic sensor. The last one uses a driver with two PWM signals instead of four.

**What is asked.** Speeds up to 10 rad/s in both directions, sudden or gradual, then a stop.

**What must happen.** The motor must hold each speed.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Stepper*: a NEMA 17 on 12 V.

[All the tests](README.md)
