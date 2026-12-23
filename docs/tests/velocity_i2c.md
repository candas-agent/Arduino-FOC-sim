# velocity_i2c

**Setup.** A magnetic sensor read over I2C, which is slower than SPI, on the small motor.

**What is asked.** Speeds in both directions. In one test the sensor stops answering for a moment while the motor turns.

**What must happen.** The motor must hold each speed, and find its speed again after the lost readings.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Small motor*: a gimbal motor on 12 V, with a bare rotor or with a load.

[All the tests](README.md)
