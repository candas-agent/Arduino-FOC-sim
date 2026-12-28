# commander_cs_encoder

**Setup.** An encoder and a current measurement; everything is set with commands on the serial port.

**What is asked.** The newer functions of the library: automatic tuning of the current control (also with missing or wrong values), current estimated instead of measured, position control without a speed loop, extra targets added by the user.

**What must happen.** The tuning must give the right values, a wrong value must be refused, and the motor must keep running.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

[All the tests](README.md)
