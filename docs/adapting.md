# Other library versions, other code

## Another library version

| Test | Command |
|---|---|
| a branch or a tag | `--lib dev`, `--lib master` |
| a pull request | `--lib pull/123` |
| a pull request merged into today's dev (an old one: without the changes made in dev since) | `--lib dev+pull/123` |
| all the open pull requests, in one table | [pull-requests.md](pull-requests.md) |
| a commit, a fork | `--lib simplefoc/Arduino-FOC@<full sha>`, `--lib someone/Arduino-FOC@my-branch` |
| a local checkout (uncommitted changes included) | `--lib ../Arduino-FOC` |
| compare with a live run of another version | `--against dev` (default: the stored dev reference) |
| some scenarios only | `--filter 'velocity_hall/*'`, `--list` |

Sketches that use Arduino-FOC-drivers take it at a pinned commit; `--drivers owner/repo@ref` tests another.

## Another sketch or your own code

**Another sketch** (a library example, a sketch of this repository in [sketches/](../sketches), or your own code): an
entry in [tests/examples.yaml](../tests/examples.yaml) with its path, the pins written in the sketch mapped to the
simulated signals (`pin_en`, or one enable per phase `pin_en_a` / `pin_en_b` / `pin_en_c`: a low pin lets that phase float, `pin_hall_a`..., `pin_enc_a`..., `pin_cs_a`..., current sense gain), the quantity its
target command controls, then a matrix entry. Any sketch that uses the generic SimpleFOC classes and the Arduino API
runs unchanged; code that needs MCU registers or another library needs a stub in [sim/arduino](../sim/arduino).

**The other magnetic sensors**: an example that carries the I2C or analog sensor line commented out under the SPI one is
declared with `derive: i2c` or `derive: analog`, wired with `i2c_chip` or `pin_mag_analog`; a `MagneticSensorPWM` needs
`pin_mag_pwm` (values: [faults.md](faults.md)).

**A 6PWM driver** (`BLDCDriver6PWM`): `pin_ah`, `pin_al`, `pin_bh`, `pin_bl`, `pin_ch`, `pin_cl` are the pins of the high
and low side of each leg, `pin_en` is optional. Example: `SIX_PWM_PINS` in [suite/targeted.py](../suite/targeted.py), used by the sketch `targeted_six_pwm`.

**A stepper motor** (`StepperMotor` with `StepperDriver4PWM` or `StepperDriver2PWM`): an example that carries the
stepper lines commented out under the BLDC ones is declared with `derive: stepper` (built with those lines used,
nothing else changed); other sketches go in `sketches/`. The motor is one with `stepper: 1` in
[tests/motors.yaml](../tests/motors.yaml) (`nema17`, `nema17_load`). Wiring: `pin_en` enables coil A (both coils when
`pin_en2` is not given), `pin_en2` coil B, `pin_dir_a` / `pin_dir_b` are the first direction pin of each coil of a
`StepperDriver2PWM` (low = positive voltage); `pin_cs_a` / `pin_cs_b` measure coils A and B. A stepper driver on a
three phase motor fails the run (monitor `wrong_driver`). A `BLDCDriver3PWM` on a stepper motor is a hybrid stepper
(`HybridStepperMotor`): coil A between legs A and C, coil B between legs B and C; `pin_cs_a` / `pin_cs_b` then measure
legs A and B (coil A and B current). `LowsideCurrentSense` on a stepper reads one shunt in the low-side return of each
H-bridge: the size of the coil current, without its sign. On a three phase motor: [time to measure](faults.md#low-side).
