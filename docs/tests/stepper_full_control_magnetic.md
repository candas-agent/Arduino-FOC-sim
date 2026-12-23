# stepper_full_control_magnetic

**Setup.** A stepper with a magnetic sensor, controlled by commands on the serial port.

**What is asked.** Position, speed and torque control; every setting read and changed; then a sudden load, a motor switched off and on, an unplugged coil, a supply drop.

**What must happen.** The motor must follow in every mode and find its speed again after each problem.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Stepper*: a NEMA 17 on 12 V.

[All the tests](README.md)
