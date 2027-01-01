# Faults, trapezoid, motor measurement and long runs

**What is tested.** What the usual end-to-end tests leave out, on about 900 combinations of motor, sensor, driver and settings:

- something goes wrong while the motor turns: the program stops for 20 ms, the load rises at once, a hall wire breaks. Or two hall
  wires, or the wires of a current sensor, are exchanged from the start;
- the trapezoidal control of the motor, in place of the smooth one;
- the measurement of the resistance and inductance of the motor by the library;
- a minute of rotation, while the clock of the board goes back to zero, as it does every 71 minutes.

**What must happen.** After a fault the current must not run away. The measured values must be those of the motor. The speed must hold
until the end. And the motor must do as well as with the `dev` version.

These tests are played by hand, and for the changes of this repository that can move them.

[All the tests](README.md)
