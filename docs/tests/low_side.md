# From start-up to the limits, with a low-side current sense

**What is tested.** The same steps as the end-to-end tests, on the motors with three phases whose current is measured. The current is now
read under the lower transistors, which is possible only while they are on, as on many cheap boards.

**What must happen.** The voltage is limited so that there is always enough time to measure. Every reading must be right, and the
motor must do as well as with the `dev` version. A failure is then due to the change, not to a voltage limit set too high.

These tests are played only for the changes about the current: its measurement, its control, the voltage sent to the motor.

[All the tests](README.md)
