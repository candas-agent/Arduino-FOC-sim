# calibrated_magnetic

**Setup.** A magnetic sensor whose magnet is badly centred, with the `CalibratedSensor` of the drivers library.

**What is asked.** 3 rad/s with the calibration, without it, then with it again.

**What must happen.** The motor must turn clearly more smoothly with the calibration.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

[All the tests](README.md)
