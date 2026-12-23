# startup_gimbal_hall, startup_hub_hall, startup_drone_hall

**Setup.** Hall sensors on the small, hub or drone motor.

**What is asked.** The rotor starts at several angles. On the hub motor, current sensors wired the wrong way are tried too.

**What must happen.** The position and direction found must be the true ones, as far as hall sensors allow.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Hub motor*: a hoverboard wheel on 26 V. *Drone motor*: a small fast motor on 16 V.

[All the tests](README.md)
