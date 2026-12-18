# Arduino-FOC-sim

**Regression tests for the [SimpleFOC](https://github.com/simplefoc/Arduino-FOC) library, on a PC, with no board
and no motor.** The library and its own example sketches are compiled unmodified for the PC and run against a
simulated driver, current sense, sensors and motor. Every scenario sends serial commands over time and measures what
the simulated motor really does (speed, angle, current, NaN, over-current). One command, or one click on GitHub, tells
whether a branch, a commit or a pull request still behaves like `dev`: about 300 scenarios in under 10 minutes.
It tests the **control code** (`BLDCMotor`, PID, filters, `Commander`, the generic sensors and drivers). It does **not**
test MCU-specific code, timing or performance, real drivers or the low-level behaviour of sensors: a pass here is not
a proof that a version works on a board.

```
$ ./run_tests.sh --lib pull/123 --series full
library pull/123: 4c1d... built in 6 s, ran 289 scenarios in 7 min
289 scenarios, 279 passed, 0 failed, 5 known bugs, 5 fail on the reference too  ->  out/report.md
```

## What it finds, and what it does not

It finds changes of behaviour in the control code: a gain or sign error, a broken filter or speed estimate, an
alignment or index search that no longer works, a target that is dropped, a NaN, an over-current, a Commander reply
that changed. Replayed on old versions, it catches past bugs of the library (#192 NaN at a direction change, #404
`motion_downsample` target, #214 `Trapezoid_150`, #118 `phase_resistance`, #110 jump at start-up), and on `master`
the encoder examples fail (index search, fixed in `dev`).

It is **not** made for:

- performance and timing (loop time, CPU load): the simulated MCU is infinitely fast, time is simulated;
- MCU-specific code: `hardware_specific/` (timers, PWM and ADC registers, injected ADC, DMA, interrupt priorities and
  latency) is never compiled; the simulated board replaces it;
- real drivers (gate drivers, DRV83xx SPI configuration) and the low-level side of sensors (SPI / I2C timing, bit
  masks of a given chip, noise of a real encoder);
- absolute numbers: the motors are estimated, so an overshoot of 20 % says little about a real motor. The suite
  compares **library versions on the same simulated motor**.

## How it works

The library is compiled with `g++` for the PC. Its generic hardware functions are weak symbols; this repository
provides strong ones that talk to a simulated board ([sim/hal.cpp](sim/hal.cpp)), so no line of the library or of
the examples is changed:

| Virtual module | What the library calls | What the simulation does |
|---|---|---|
| PWM driver | `_configure3PWM`, `_writeDutyCycle3PWM`, enable pin | a 3-phase inverter switching every PWM period, optional dead time |
| Current sense | `analogRead` of the inline sense pins | true phase current x gain, 10-bit ADC, optional noise / gain / offset error |
| Hall sensors | `digitalRead`, pin interrupts (`attachInterrupt`, PciManager) | edges from the true rotor angle, optional placement error and jitter |
| Encoder | A / B / index pins and interrupts | quadrature edges from the true angle, index once per turn |
| Magnetic sensor | `SPI.transfer16` (AS5047 / AS5147 protocol) | 14-bit angle with parity |
| Serial | `Serial` | commands written by the scenario at given times; replies recorded |
| Clock | `micros`, `delay` | simulated time: each `loop()` lasts 100 us, each `micros()` call 1 us |
| Motor | (none) | dq model: R, L, kv, pole pairs, inertia, friction, cogging, back-EMF harmonics ([sim/model](sim/model)) |

Simulator monitors check the true model state at every step (phase current, speed, NaN duty cycle or state) and a
scenario can inject faults: lost hall interrupts, swapped or unplugged hall wires, a blocking loop, a supply change,
a load torque.

Sketches that use the [Arduino-FOC-drivers](https://github.com/simplefoc/Arduino-FOC-drivers) library
(SmoothingSensor, MXLEMMING observer) get the folders they need from a pinned commit of it (`--drivers` to test
another). An example marked `arch: 32` is built as 32-bit code (`unsigned long` of 32 bits as on the MCUs: needs
`g++-multilib`), so a scenario can start the clock just before `micros()` wraps around.

## Perfect board or faults

By default every test runs on a **perfect** board, motor and sensors: no dead time, no noise, exact current
readings, sensors exactly where they should be. This makes results exact and repeatable, but a few bugs only show
because the values are exactly zero or exactly equal. For example, the sensorless MXLEMMING test fails on `dev`
because the observer flux starts at exactly 0 and `_atan2(0, 0)` returns NaN. On a real board, current sense noise
hides this bug. **A failure seen only on the perfect board may not show on real hardware.** The report shows which
variants pass ("not on: ...").

Imperfections come in two ways:
- **Variants** ([tests/variants.yaml](tests/variants.yaml)) run a whole test again on an imperfect motor or board. In
  the full series, every generated test also runs on each variant (columns of the report).
- **Injected faults**: `sim:` steps of a scenario change something at a given time, such as losing a hall edge or
  dropping the supply. The report lists them after the test description ("injected: ...").

What can be set, per element. Variant values go under `model:` in a variant or in a scenario's `override:`. Fault
values go in a `sim:` step.

| Element | Variant / model value | Injected fault (`sim:` step) |
|---|---|---|
| Inverter (PWM driver) | `td` dead time [s], `tsw` extra switching delay [s], `vf` diode drop [V], `rds` MOSFET resistance [Ohm], `pwm` frequency [Hz] | |
| Supply | `vbus` [V] | `vbus=<V>`: supply change |
| Motor | `R`, `L` (or `Ld` / `Lq`), `kv`, `pp`, `J`, `B`, `tc`, `ts` / `vs` (breakaway friction); `scale:` multiplies R, L, kv against the values in the sketch; `cog` / `ncog` cogging torque; `h5` / `h7` back-EMF harmonics; `th0` start angle | `load=<N m>`: braking load torque |
| Current sense (inline) | `cs_noise` [A sd], `cs_gain_err`, `cs_off` [A] (phase A), `cs_gain` [V/A], `cs_bits`, `cs_vref` | |
| Hall sensors | `hea` / `heb` / `hec` placement errors, `hjit` edge jitter [electrical deg] | `hall_drop=<n>`: next n edges lost; `hall_swap=ab/bc/ca/none`: wires swapped; `hall_open=a/b/c/none`: wire unplugged |
| Encoder | `ppr` lines per turn, `enc_index` index position [turn] | |
| Magnetic sensor (SPI) | `mag_offset` sensor reading at power-up, rotor at its start angle [turn] (default 0.1; 0.8-1 turn found #121) | |
| MCU timing | `loop_us` duration of one `loop()` [us], `micros_us` cost of a `micros()` call, `micros_start` clock at power-up [us] (32-bit builds: wrap-around) | `loop_pause=<s>`: one late `loop()` |
| Simulation | `model_div` model steps per PWM period (48; 8 for long runs), `seed` noise seed | |

Monitors on the true model state, per scenario (`monitors:`): `i_max` / `i_t` phase current limit and duration,
`i_max_setup` (during `setup()`), `w_max` speed limit; NaN duty cycle or model state always fails.

## Quick start

Linux, macOS or WSL with `g++` (C++17), `git` and Python 3:

```
pip install -r requirements.txt       # PyYAML, matplotlib
./run_tests.sh                        # simplefoc/Arduino-FOC@dev, quick series (~15 s)
./run_tests.sh --lib pull/123 --series full
```

| Test | Command |
|---|---|
| a branch or a tag | `--lib dev`, `--lib master` |
| a pull request | `--lib pull/123` |
| a commit, a fork | `--lib simplefoc/Arduino-FOC@<full sha>`, `--lib someone/Arduino-FOC@my-branch` |
| a local checkout (uncommitted changes included) | `--lib ../Arduino-FOC` |
| compare with a live run of another version | `--against dev` (default: the stored dev reference) |
| some scenarios only | `--filter 'velocity_hall/*'`, `--list` |

**On GitHub, without installing anything:** the *Simulation suite* workflow has a *Run workflow* button (library,
series, comparison). It runs the quick series on every push to `main` and `dev`; the full series (about 10 min, more with the long
scenarios) is run by hand from time to time and before a release. The
*Upstream pull requests* workflow runs the quick series on each open pull request of simplefoc/Arduino-FOC whose
changes can affect the suite (changes to `hardware_specific/` only are skipped).

## Reading the report

`out/report.md` (also on the workflow run page) has one line per test: what it does, a link to its definition, one
column per motor / board variant, and the reason of a failure in one sentence:

| Result | Meaning |
|---|---|
| pass | same behaviour as the reference (within 10 %) |
| **FAIL** | worse than the reference, or a health check failed: the version under test changed something |
| *known bug* | a reported library bug, still there ([tests/edge_cases.yaml](tests/edge_cases.yaml)); does not fail the suite. "fixed?" when it passes |
| *ref fails* | the reference version fails it too (e.g. under a variant it cannot handle): not a regression |

Each cell links to `details.md`: the measures of each phase and a plot of the true speed / angle / current.

## How a test passes

A scenario = a sketch + a motor + a variant + commands over time ([tests/scenarios.yaml](tests/scenarios.yaml)). Most
are generated: every example x motor x setpoint profile of a matrix entry, on the perfect board and motor (quick and
full series) and on each imperfect variant ([tests/variants.yaml](tests/variants.yaml): cogging, back-EMF harmonics,
motor values different from the sketch, hall errors, dead time, slow MCU, current sense errors; full series only).
Each command opens a phase, measured on the true model state: settling time, overshoot, steady-state error, ripple,
current ripple; in angle mode the move between two holds.

A scenario fails on: a monitor (over-current, over-speed, NaN), `setup()` not ready, the sketch printing "failed" or
"error", a reply not matching its `expect`, a phase that never settles, an absolute limit, or a measure worse than
the reference (`tests/reference/dev.json`, dev on the same scenario) by more than 10 % plus a small floor. No
threshold is written by hand.

**Reproducible:** no random input (fixed seeds), the same compiler and flags give bit-identical results; the workflows
pin `g++-13` on Ubuntu 24.04, the compiler of the stored reference.

## Writing a test

A setpoint profile is picked up by every example of its matrix entries:

```yaml
profiles:
  speed:
    reverse: {steps: [[1, 20], [3, -20], [5, 0]]}      # [time after setup() in s, value]: sends T20, T-20, T0
matrix:
  - {examples: [velocity_encoder], motors: [gimbal, gimbal_load], profiles: [step, reverse]}
```

A hand-written scenario sends any command, checks replies, injects faults and says what to measure:

```yaml
scenarios:
  full_control_hall/modes:
    example: full_control_hall
    motor: gimbal_load
    steps:
      - {t: 0.0, send: AVP0.3, expect: "^PID vel\\| P: 0\\.300$"}   # reply check
      - {t: 0.0, send: AC1}                                       # velocity mode
      - {t: 0.5, send: A10, quantity: speed, target: 10}          # measure the speed after this command
      - {t: 3.0, sim: hall_drop=1, quantity: speed, target: 10}   # fault made by the simulator
```

An angle target can be checked in the magnetic sensor's own frame (absolute, as the library sees it) with
`frame: sensor` on the step; otherwise angles are measured as moves between setpoints.

A known library bug: the same scenario with `known_bug: "<issue>: <what happens>"`.

**Another sketch** (a library example, a sketch of this repository in [sketches/](sketches), or your own code): an
entry in [tests/examples.yaml](tests/examples.yaml) with its path, the pins written in the sketch mapped to the
simulated signals (`pin_en`, `pin_hall_a`..., `pin_enc_a`..., `pin_cs_a`..., current sense gain), the quantity its
target command controls, then a matrix entry. Any sketch that uses the generic SimpleFOC classes and the Arduino API
runs unchanged; code that needs MCU registers or another library needs a stub in [sim/arduino](sim/arduino).

**Long runs**: the model step can be made coarser for one scenario (`override: {model: {model_div: 8}}`, 2.6x
faster, speed within 0.01 rad/s): `full_control_magnetic/long_run` turns for 16 simulated minutes in about a minute.

**Random campaign** ([tests/fuzz.yaml](tests/fuzz.yaml), full series): for each seed, a script of random Commander
commands (targets, motion and torque modes, disable / enable) and simulator events (supply drops, load, late loops,
hall faults). Only the health checks apply. A failure is replayed with `--filter 'fuzz/<sketch>/<seed>'`.

**A new motor**: an entry in [tests/motors.yaml](tests/motors.yaml). **A new variant**: an entry in
[tests/variants.yaml](tests/variants.yaml). After a deliberate change of `dev`, regenerate the reference:
`./run_tests.sh --series full --no-reference --save-reference tests/reference/dev.json`.

## Testing the tool

`python3 selftest/run_selftests.py` (workflow on every push): the measures on known signals, the motor model against
hand formulas, two identical runs, and deliberately broken copies of the library (PID gain, filter, inverse Park sign,
hall speed, current sense gain) that the suite must fail.

## Layout

```
run_tests.sh      one command: build, run, report
suite/            scenarios and checks (run_suite.py), measures, report, build, library fetch, PR workflow
sim/              simulated hardware (hal.cpp), Arduino API for the PC (arduino/), motor and board model (model/)
tests/            examples, motors, variants, scenarios, edge cases, random campaign, reference
sketches/         feature, edge-case and Arduino-FOC-drivers sketches of this repository
selftest/         tests of the tool
```

## Limits and next steps

Not simulated yet: I2C sensors (AS5600), stepper motors, low-side current sense, the other Arduino-FOC-drivers
sensors and drivers, sensorless edge cases, runs of hours. Motor values are estimated, not
measured. Contributions welcome: an issue or a pull request with a scenario.

## License

MIT. SimpleFOC is downloaded at run time, not copied here.
