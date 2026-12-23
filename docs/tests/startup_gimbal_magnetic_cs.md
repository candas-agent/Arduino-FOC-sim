# startup_gimbal_magnetic_cs

**Setup.** A magnetic sensor and a current measurement, on the small motor.

**What is asked.** The current sensors are wired correctly, then one or both the wrong way round.

**What must happen.** The library must notice and correct it: the current in the motor must then be the requested one.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Small motor*: a gimbal motor on 12 V, with a bare rotor or with a load.

[All the tests](README.md)
