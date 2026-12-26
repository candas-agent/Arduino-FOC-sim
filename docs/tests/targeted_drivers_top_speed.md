# SmoothingSensor and observer, top speed

**What is tested.** A hoverboard wheel, an outrunner of an electric skateboard and a drone motor speed up to their top speed, in both directions, then hold two chosen speeds. The angle comes from hall sensors with the `SmoothingSensor`, or from the MXLEMMING observer. The start itself is made with another sensor.

**What must happen.** The angle used by the control must stay close to the true one, the current must make torque and not heat only, and the speeds must be held.

[All the tests](README.md)
