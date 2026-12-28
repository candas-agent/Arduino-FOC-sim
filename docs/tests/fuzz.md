# fuzz

**Setup.** Three sketches: the hub motor with hall sensors, and the small motor with hall sensors or a magnetic sensor.

**What is asked.** Random events: new targets, changes of mode, motor switched off and on, supply drops, sudden loads, faults of the hall sensors. Each number is one random list, always the same.

**What must happen.** Movement is not judged. The current must stay safe, no invalid number may appear and the sketch must report no error.

*Small motor*: a gimbal motor on 12 V, with a bare rotor or with a load. *Hub motor*: a hoverboard wheel on 26 V.

[All the tests](README.md)
