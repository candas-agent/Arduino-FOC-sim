# edge_hub_hall, edge_hub_hall_dead_time

**Setup.** The hub motor with hall sensors and a current measurement.

**What is asked.** Normal running first. Then one problem per test: a hall wire unplugged or swapped, a late loop, current sensors wired the wrong way, a change of mode at speed, a limit lowered, a strong braking with a
supply that takes no energy back, a battery, or a brake resistor.

**What must happen.** What the library can correct must be corrected, the current must stay within its limit, the motor must not run away, and the braking must not raise the
supply voltage to a level that destroys the board.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Hub motor*: a hoverboard wheel on 26 V.

[All the tests](README.md)
