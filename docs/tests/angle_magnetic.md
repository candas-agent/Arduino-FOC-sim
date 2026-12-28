# angle_magnetic

**Setup.** A magnetic sensor, on the small motor with a light rotor.

**What is asked.** Moves of one turn, half a turn and very small ones. In one test the sensor is close to the end of its turn at power-up.

**What must happen.** Each move must have the right size, and the motor must go to the requested angle, not one turn away.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Small motor*: a gimbal motor on 12 V, with a bare rotor or with a load.

[All the tests](README.md)
