# SmoothingSensor

**What is tested.** The `SmoothingSensor` of the drivers library, which fills in the position between two readings, behind hall sensors and behind a sensor that is slow to answer. The movement is known: slow, fast (7000 rpm with halls), back and forth, stopped, thousands of turns.

**What must happen.** At a constant speed the angle must be the true one. Just after a change of speed it may be wrong, by one hall position at most.

[All the tests](README.md)
