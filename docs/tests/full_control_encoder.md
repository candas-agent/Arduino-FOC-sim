# full_control_encoder, full_control_hall, full_control_magnetic

**Setup.** The example that accepts commands on the serial port, with an encoder, hall sensors or a magnetic sensor.

**What is asked.** Position, speed and torque control one after the other. Depending on the sensor, also: every setting read, changed and read back; a new calibration while running; 15 minutes of turning.

**What must happen.** The motor must follow in every mode, each reply must be the right one, and nothing may drift after thousands of turns.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

[All the tests](README.md)
