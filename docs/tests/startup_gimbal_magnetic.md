# startup_gimbal_magnetic, startup_hub_magnetic, startup_drone_magnetic

**Setup.** A magnetic sensor on the small, hub or drone motor.

**What is asked.** The library calibrates itself at start-up, with the sensor turned to several positions or mounted the other way round, and with motors of different resistance, inductance, speed constant and weight. On the drone motor, current sensors wired the wrong way are tried too.

**What must happen.** The position and direction found must be the true ones of the simulated motor.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Hub motor*: a hoverboard wheel on 26 V. *Drone motor*: a small fast motor on 16 V.

[All the tests](README.md)
