# full_control_magnetic_32

**Setup.** The example that accepts commands on the serial port, with a magnetic sensor. Numbers are stored as on a real 32-bit board.

**What is asked.** 20 rad/s while the clock of the board goes back to zero, as it does every 71 minutes.

**What must happen.** The motor must keep turning as if nothing had happened.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

[All the tests](README.md)
