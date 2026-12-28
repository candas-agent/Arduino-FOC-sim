# Feed-forward, open loop, stop and limits

**What is tested.** The extra voltage or current that a program can add to what the control calculates (`feed_forward_voltage`, `feed_forward_current`). Then the angle and the speed that the library gives itself when it turns a motor without a sensor. Last, `disable()`, `enable()` and a torque request above the limit.

**What must happen.** It must be added once, whatever the number of times the fast torque loop runs between two steps of the motion control. Without a sensor, the angle and the speed must be right in both directions. `disable()` must cut the driver, `enable()` must start again without anything left from before, and the torque must stay at its limit.

[All the tests](README.md)
