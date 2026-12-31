# Sensorless observer

**What is tested.** The MXLEMMING observer, which works out the angle of a motor without a sensor, from its voltages and currents. It receives the exact values of a motor that turns at a known speed, in both directions. A second case looks at the voltage that the library gives to the observer with each modulation.

**What must happen.** The angle must follow the one of the motor, also when the values of the motor (resistance, inductance, KV) are given to the program after the observer is created.

[All the tests](README.md)
