# encoder_500, encoder_2048, encoder_16384

**Setup.** The encoder example with a coarse (500 lines per turn), usual (2048) or very fine (16384) encoder. The small motor drives a load.

**What is asked.** Speeds of 2, 5, 10 and 30 rad/s, in both directions.

**What must happen.** The motor must hold each speed. With 500 lines, the start-up calibration is checked too.

As in every example test, the sketch must also compile and start without error, each target must be reached in time, and the
current must never become dangerous. The result must be as good as on `dev`: not slower, not rougher.

*Small motor*: a gimbal motor on 12 V, with a bare rotor or with a load.

[All the tests](README.md)
