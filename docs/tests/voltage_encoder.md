# voltage_encoder, voltage_hall, voltage_magnetic

**Setup.** The motor with a load is driven by a simple voltage, with an encoder, hall sensors or a magnetic sensor.

**What is asked.** 1 V, -1 V, then 0 V.

**What must happen.** The motor must settle at the same speeds as on `dev`.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

[All the tests](README.md)
