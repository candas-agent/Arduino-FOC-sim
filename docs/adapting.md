# Other library versions, other code

## Another library version

| Test | Command |
|---|---|
| a branch or a tag | `--lib dev`, `--lib master` |
| a pull request | `--lib pull/123` |
| a commit, a fork | `--lib simplefoc/Arduino-FOC@<full sha>`, `--lib someone/Arduino-FOC@my-branch` |
| a local checkout (uncommitted changes included) | `--lib ../Arduino-FOC` |
| compare with a live run of another version | `--against dev` (default: the stored dev reference) |
| some scenarios only | `--filter 'velocity_hall/*'`, `--list` |

Sketches that use Arduino-FOC-drivers take it at a pinned commit; `--drivers owner/repo@ref` tests another.

## Another sketch or your own code

**Another sketch** (a library example, a sketch of this repository in [sketches/](../sketches), or your own code): an
entry in [tests/examples.yaml](../tests/examples.yaml) with its path, the pins written in the sketch mapped to the
simulated signals (`pin_en`, `pin_hall_a`..., `pin_enc_a`..., `pin_cs_a`..., current sense gain), the quantity its
target command controls, then a matrix entry. Any sketch that uses the generic SimpleFOC classes and the Arduino API
runs unchanged; code that needs MCU registers or another library needs a stub in [sim/arduino](../sim/arduino).

**A stepper motor** (`StepperMotor` with `StepperDriver4PWM` or `StepperDriver2PWM`): a motor with `stepper: 1` in
[tests/motors.yaml](../tests/motors.yaml) (`nema17`, `nema17_load`). Wiring: `pin_en` enables coil A (both coils when
`pin_en2` is not given), `pin_en2` coil B, `pin_dir_a` / `pin_dir_b` are the first direction pin of each coil of a
`StepperDriver2PWM` (low = positive voltage); `pin_cs_a` / `pin_cs_b` measure coils A and B. A 3PWM driver on a
stepper motor, or a stepper driver on a three phase motor, fails the run (monitor `wrong_driver`).
