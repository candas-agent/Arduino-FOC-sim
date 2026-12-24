# Feed-forward and open loop

**What is tested.** The extra voltage or current that a program can add to what the control calculates (`feed_forward_voltage`, `feed_forward_current`). Then the angle and the speed that the library gives itself when it turns a motor without a sensor.

**What must happen.** It must be added once, whatever the number of times the fast torque loop runs between two steps of the motion control. Without a sensor, the angle and the speed must be right in both directions.

[All the tests](README.md)
