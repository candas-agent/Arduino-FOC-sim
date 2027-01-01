# Phased suite

`python3 suite/phased.py` plays **one generic sketch** ([sketches/phased](../sketches/phased/phased.ino)) through the
phases of a motor's life, on many combinations of hardware and settings. It complements the example-based suite
(`run_tests.sh`): instead of a scenario written for each sketch, the same phases run everywhere and the same rules
judge them.

## Combinations

Axes ([tests/phased.yaml](../tests/phased.yaml)): motor, sensor (hall, hall behind the SmoothingSensor of
Arduino-FOC-drivers (`hall_smooth`), encoder, magnetic on SPI, I2C, analog or PWM (`magnetic`, `magnetic_i2c`,
`magnetic_analog`, `magnetic_pwm`), MXLEMMING observer, open
loop), driver (3PWM with or without inline current sense, stepper 2PWM, stepper 4PWM with or without current sense,
`hybrid`: stepper on a 3PWM driver, `HybridStepperMotor`; `_cs`: current sensors on phases A and B, `_cs_ac`, `_cs_bc`,
`_cs_abc`: on the phases named), torque mode
(voltage, dc_current, foc_current, estimated_current), angle mode (cascade, no cascade, cascade with velocity
feed-forward), modulation (SinePWM, SpaceVectorPWM; Trapezoid_120 / _150 with `--trapezoid`), board / motor variant
([tests/variants.yaml](../tests/variants.yaml)) and injected fault (`--faults`). The combinations are:

- the **full product** of the axes that change the library code path (motor, sensor, driver, torque mode, angle mode,
  modulation: `full_product` in the yaml) on the ideal variant (`perfect`), about 700 combinations;
- plus all **triples** of values of every axis, variants included (`strength: 3`; a greedy covering generator with a
  fixed seed): every board / motor variant meets every pair of values of two other axes at least once. `--strength 2`
  plays all pairs instead.
- `added_values` in the yaml: values added to an axis after the reference was made get the same two sets on their own
  (stepper on a 4PWM driver without current sense: 44 combinations; hybrid stepper, without current sense and with
  sensors on A B, A C, B C and A B C: about 590), or with `cover: pairs` only the pairs of values not played yet
  (three-phase motors with sensors on A C, B C and A B C; magnetic sensors on I2C, analog and PWM: about 55). The other
  combinations, and their reference, do not change; only the runs of the new values are added to `phased.json`.

The current sensors are always given to the library as they are wired: every other order and sign is in the
[targeted tests](targeted.md).

Impossible combinations are excluded (`valid()` in
[suite/phased.py](../suite/phased.py)): a stepper has no hall sensor, a current mode needs current sense, voltage open
loop only on motors of 1 Ohm or more, the observer needs current sense, and so on. Two exclusions are physics or
usage rather than impossibility: voltage mode with the dead time variant on a motor under 1 Ohm (no current feedback,
the voltage lost in the dead time is worth amps), and a hall sensor with the no-cascade angle mode (the PD damps only
with the velocity, which a hall sensor gives late, held or zero between edges: the angle hunts by about 1 rad). `--trapezoid` and `--faults` add
their own covering sets to the default one, which stays the same; [`--special`](#special) plays only what these options add.

One build per motor, sensor and driver, and one more for the dead time variant, whose alignment voltage is raised by what the dead
time takes (`dead_time_loss()`), as its user would do (the drone has a shorter dead time, see `dead_time` in
[tests/phased.yaml](../tests/phased.yaml)): the rest (variant, modulation, start phase) is set at run time.

With the dead time variant, the sensorless runs of the gimbals and of the hub do not hold their low speeds, on `dev` too:
the observer works with the voltage that was asked, and the dead time takes a part of it that is comparable to the
back-emf there. The reference holds these failures.

## Phases

The report has one foldable table per sensor (open when a run fails), one line per run. Each phase is a column title over
one sub-column per step (names in the table below; only those played by the runs of the table). A mouse over a title
shows a short explanation, a click on a phase opens this table. One symbol across the whole phase: it was skipped, or it
failed on dev and passes now (the reference has one result per phase, not per step). The start-up is shown as two
phases, `sensor` and `current`. A wrong value is found by comparison with the model, a stop by the last debug message of
the library, which is silent between the index search and the direction: a stop there counts as `index`. A failure that
cannot be placed (e.g. the messages have changed) is one more step, `init`. A report above 1 MB, the limit of GitHub for
the page of a run, has no steps.

| phase | what runs | steps | pass if |
|---|---|---|---|
| <a name="build"></a>build | the sketch is compiled with the tested library | | no compiler error |
| <a name="sensor"></a>sensor (init: `prologue` in the code) | `setup()`: sensor init and alignment, index search; sensorless: open-loop spin-up, then the loop closes at speed | `index` (encoder index search), `dir` (direction and pole pairs), `zero` (electrical angle); sensorless: `spin-up` | direction and zero angle of the alignment = the model's; no warning; hall state decoded by the library = the model's |
| <a name="current"></a>current (init) | `setup()`: current sense alignment (order and sign of the phases) | | no alignment error |
| <a name="charac"></a>0 (`--phase0`) | `characteriseMotor()` then `tuneCurrentController()` with the measured R and L | `R and L`, `gains` | R, L within 20 % of the model; gains within 10 % of phase 1 |
| <a name="tune"></a>1 tune | `tuneCurrentController()` with the true R and L; then an iq step, rotor held | `gains`, `step`, `stop` | gains = P L 2 pi bw, I R 2 pi bw; the true iq reaches the target |
| <a name="torque"></a>2 torque | the combination's torque mode, rotor held: targets +x, -x, 0 | `+`, `-`, `0` | the true iq reaches each target (estimated_current: x R / (R + MOSFET resistance)) |
| <a name="velocity"></a>3 velocity | step, reversal, slow speed, stop (open loop: velocity_openloop) | `step`, `reverse`, `slow`, `stop` (open loop: no `slow`); sensorless: `step`, `faster`, `back` | settles within the band, overshoot, settling time; open loop, bare stepper and hall: mean speed (angle travelled / time) within 2 % (hall, hall_smooth: or half the band) |
| <a name="angle"></a>4 angle | cascade, no cascade or angle_openloop: hold, then relative moves +a, -a; angle_openloop: then a move to a negative angle | `hold`, `move`, `back`; open loop: `negative` | each move within the angle tolerance |
| <a name="ff"></a>5 ff | angle ramp with `feed_forward_velocity` (cascade_ff only) | `hold`, `ramp`, `end`, `dist` | the mean speed over the last quarter of the ramp (hall sensors: second half, stick-slip on the hub) = the ramp rate; the move matches the ramp |
| <a name="limits"></a>6 limits | current (or voltage) limit lowered during a speed step; velocity limit lowered during an angle move | `current`, `speed` | true current amplitude (10 ms mean) under 1.3 x the limit (1.6 x with estimated_current; hall: the true torque current iq, 50 ms mean, see below); the speed settles at the limit |
| <a name="fault"></a>7 fault (`--faults`) | loop pause, load step or unplugged hall wire while turning | `before`, `after` | no runaway: true current above 2 x the limit for at most 20 ms |
| <a name="endurance"></a>8 endurance (`--endurance <s>`) | velocity mode for `s` seconds, half forward, half backward (sensorless: forward twice) | `+`, `-`, `current` | mean speed held; true current within the limit all along |

**After a failure.** The phases depend on each other: start-up, current loop, torque, velocity, then position. A new
failure in the init, tune, torque or velocity phase, or in the position phase in open loop, **stops the run**: the next
phases show ➖ (skipped; an empty cell is a phase that is not part of the test) and the phase to look at is named in the
details under the table. They would mostly show the consequences of the first error. (One simulation plays the whole
time line, so they did run, but they are not judged.)

Not stopped:
- a phase that already fails in the reference (dev), or a known bug when the run has no reference: it would hide what
  the tested version breaks in the next phases;
- a failure in the characterisation (phase 0: the next phases use the true motor values), in the closed-loop position,
  or in a later phase.

Such a run is played again **from the next phase** (`from angle` in the report, `~from<index>` in the ids): the sensor alignment is skipped with the
model's true direction and zero angle, as a stored calibration would be, and the gains and control mode of the skipped phases are set. `--keep-going` does this after every failure;
`--save-reference` implies it, so that the reference has every phase.

**Gains** are not tuned by hand: they are computed from the true motor values (`gains()`): current loop from R, L and
a bandwidth (at most a tenth of the loop rate); velocity PI from J, the friction B (plus the back-emf damping kt ke / R
in voltage mode) and the torque constant for a velocity bandwidth; angle P a quarter of it (cascade), or a PD stiff
enough for the friction and detent torques (no cascade). Per motor, only bandwidths and targets are chosen
(phased.yaml): the hub motor's velocity bandwidth is 20 rad/s because its dry friction (0.37 A) makes a softer loop
stick before the target; stepper speeds are scaled down in voltage mode (the q voltage is capped at current limit x R
and the coil inductance eats it).

**Observer runs** get one ADC LSB of current sense noise (`observer_cs_noise_lsb`): a real current sense is never
exactly 0 at rest, and with an exact 0 the observer flux stays at (0, 0), where `_atan2(0, 0)` is NaN on dev
(simplefoc/Arduino-FOC#583; kept in the targeted test extremes/angles).

**Hall sensors** (no angle interpolation in `HallSensor`; `hall_smooth` interpolates and keeps the strict current checks): the field turns by 60 electrical degrees at each edge. At
speed the back-emf then drives phase current spikes of about 2.5 x the current limit through the inductance before the
current loop catches up, and the speed ripples between edges. Both are physics of an uninterpolated hall angle, so the
limit phase judges the torque current iq instead of the amplitude, and speeds are judged on their mean.
Torque current at rest with halls: the library's angle is the last edge's, so the field is up to one sector off the
rotor and the true iq is target x cos(error); it is judged on its mean, between 0.5 and 1.05 x the target (the
library's own loop is exact: 0.865 A for 1 A with the rotor parked 30 degrees into a sector).
Known limits (not library bugs) are listed with the known bugs in `tests/phased.yaml` ("known limit"): shown in the
report, they do not fail the suite.
`hall_smooth` speeds are judged on their mean too: near 0 it hunts by the same +-1 rad/s as the plain hall sensor (dry
friction between edges; same with `phase_correction` 0).

**Drive**: the phases are driven by the sketch's own code (`%` script lines of the scenario). One run per sensor is
played again through the Commander (`@commander`, same commands as `M...` lines) and must give exactly the same
trace. Relative moves, the target ramp and the feed-forward have no Commander command and stay code.

## Status

- `pass` / `fail`. A phase whose result differs from the same run on dev (the reference) shows both, dev first: `✅→❌`
  broken, `❌→✅` fixed. `fixed`: failed on dev, every phase passes now. `known bug`: a failed run matching `known_bugs:`
  in phased.yaml (reported upstream, does not fail the suite) that fails only in the phases that fail on dev too: a new
  failing phase makes it a `fail`; `informative`: a trapezoid run that fails where dev fails too (a phase that passed in
  the reference and fails now is a `fail`).
- `does not compile`: nothing ran: ❌ in the `build` column, ➖ in every phase; the compiler error is at the top of the
  report. A run that freezes or is stopped fails in the phase it was in; the phases before keep their result, the next
  ones follow the rule above ([report.md](report.md)).
- Compared with `tests/reference/phased.json` (dev) like the main suite: lower-is-better measures may not get worse.
  A phase that failed in the reference is not compared with its measures: only its limits count.
  Some runs are very sensitive: on dev, an inertia changed by 0.1 % moves a measure of one complete run in five beyond
  the 10 % allowed. One more call to `micros()` in the library does the same: it takes 1 us, and everything after it
  happens at another instant of the PWM period. So ([suite/spread.py](../suite/spread.py)):
  - the reference holds what dev covers by itself when it is a little varied, six times (inertia x 0.997 to 1.003 and a
    start 4 to 35 us later): the smallest and largest value
    of each measure (the 10 % come on top), the speeds that do not settle every time, and the phases that pass or fail
    depending on the variation (there, a result is never counted as a difference with dev);
  - a phase that fails is played again with three more variations (0.9995 to 1.0015, 2 to 25 us). If it failed only by
    comparison with dev and passes once, or failed a limit and passes twice, it is not a failure; it is listed under "Different from dev, but not every time" at the end of the
    report. A start-up error, a monitor (overcurrent...) or a crash is never forgiven.
  Regenerate it with `python3 suite/phased.py --no-reference --save-reference tests/reference/phased.json` (default
set). `--trapezoid`, `--faults`, `--phase0` and `--endurance` added to the default set have no reference; `--special` has one.

## <a name="special"></a>Faults, trapezoid, characterisation, endurance

`--special` plays 914 runs that the default set does not have, in four groups (`special` in [tests/phased.yaml](../tests/phased.yaml)). The run
is named after its group: `faults/hub-hall-...`.

| group | runs | what |
|---|---|---|
| `faults` | 490 | what `--faults` adds: a loop pause, a load step, an unplugged hall wire (phase 7), a current sense amplifier or hall wires exchanged at power-up. Every phase |
| `trapezoid` | 302 | what `--trapezoid` adds: Trapezoid_120 and Trapezoid_150. Every phase |
| `charac` | 62 | `characteriseMotor()` and the current gains computed from it (phases 0 and 1): all pairs of motor, sensor, current sense, modulation and board variant |
| `endurance` | 60 | 60 s of rotation (phase 8 only), all pairs of values of every axis. The clock of the board starts 30 s before the wrap of a 32-bit `micros()` (71.6 minutes after power-up): it goes back to 0 during the run, compiled as 32-bit code on a computer too (`g++-multilib`) |

19 of these faults are also played on each [simulated STM32](stm32.md). Not covered: the loss of a sensor other than a hall sensor.

On GitHub, `.github/workflows/special.yml` plays them every week on the library's `dev` (a scheduled run is started from the `main` branch), and for the pull requests of this
repository that change what they use. By hand, on any version: *Simulation suite*, *Run workflow*, `suite: special`.
Their reference, `tests/reference/special.json`, is to be made again whenever `phased.json` is: `--special --no-reference
--save-reference tests/reference/special.json`.

## On GitHub: several machines, one report

Run workflow (Actions tab, "Simulation suite") with `suite: phased` shares the runs between 18 machines at most (the free plan runs
20 jobs at once) and puts one report of the whole suite on the run page, the same as a run on one machine
([phased.yml](../.github/workflows/phased.yml), [suite/split.py](../suite/split.py)):

1. `plan`: the list of combinations and the share of each machine. The runs of a motor and a sensor stay
   together; the shares have about the same length (simulated time x PWM frequency). The library is resolved to a commit
   here, so every machine tests the same one.
2. `play` ([arm-shares.yml](../.github/workflows/arm-shares.yml)): each machine plays its share and stores its
   results. It is red only if it stopped before the end. These are ARM machines, see below.
3. `report`: the report, red if a run failed. A run without result (its machine stopped) is a failure.

The same by hand: `--plan 3`, then `--only <pairs> --part parts/<n>.json` for each share, then `--merge parts`.

### Compiled as for a board

On GitHub this suite, the examples suite (`run_tests.sh`) and the [targeted tests](targeted.md) are played with `--build stm32` ([suite/build.py](../suite/build.py)): the library and the sketch are
compiled to 32-bit ARM code with the options of the STM32 Arduino core for a Cortex-M4 (STM32G4, F4), and the machines,
which have ARM processors, run it directly. Bugs that a PC hides then show: a float converted to an unsigned integer
gives 0 for a negative number on ARM, not on a PC, so `_sin()` of a negative angle is 0 (pull request 524 of the library;
column `negative` of the open loop).

- Same reference as on a PC. On `dev` the rest of the suite has the same results on both; the last digits can differ,
  the simulated motor uses the `sin()` of the computer.
- One option differs from the board: the core lets the compiler fuse a multiplication and an addition, with one rounding
  instead of two. This changes the last digits everywhere and would need its own reference.
- `processor: arm` in `known_bugs:` ([tests/phased.yaml](../tests/phased.yaml)) is a bug that only shows on ARM; with `phase:` and
  `check:` it excuses these checks only.
- Some of the GitHub ARM machines accept 64-bit programs only. Their share goes to another machine, up to ten tries
  ([arm-share.yml](../.github/workflows/arm-share.yml)): nothing is played as 64-bit code.
- Registers, timers and interrupts are not tested this way: only the generic code of the library runs, unless a [simulated STM32](stm32.md) is
  asked for. The time a calculation takes is not tested at all.

`--build stm32-nofpu` compiles the library for a **processor without FPU** (Cortex-M3, STM32F1) instead: `__ARM_FP` is not
defined, so the code that the library has for these processors is played, and every operation on a float is a call to a
function of the compiler, as on the board. These functions round as an FPU does: same numbers and same reference, as long as the
library has the same code for both. On GitHub: *Simulation suite*, *Run workflow*, build = `stm32-nofpu`, for each of the three
suites; to be used for a change that depends on the FPU. Without asking for it, the targeted tests always play `math_no_fpu` and the
simulated STM32F103 ([stm32.md](stm32.md)) this way. Not covered: a Cortex-M0 (STM32F0, G0), an AVR, the ESP32.

On a computer the default is a normal build, where `__ARM_FP` is not defined either: a library that tests it takes its code without FPU. `--build stm32`
needs `g++-13-arm-linux-gnueabihf`, `stm32-nofpu` and the STM32F103 also need `g++-13-arm-linux-gnueabi`, and an ARM machine that runs 32-bit
programs, or `qemu-user-static` (about 25 times slower). On Ubuntu, `g++-multilib` (32-bit tests of a normal build) and the
ARM compilers cannot be installed together.

The compiled programs are not kept: they are about 2 % of the time, and a new library version has to be compiled anyway.

Options: `--list`, `--filter <glob>`, `--lib <version>`, `--phase0`, `--faults`, `--endurance <s>`, `--trapezoid`, `--special` ([above](#special)), `--strength 2|3`,
`--low-side` (below), `--board f103` (the STM32 code of the library on a simulated processor: [stm32.md](stm32.md)), `--stm32 <boards>` (below), `--build stm32` or `stm32-nofpu`, `--keep-going`, `--no-continue`, `--reuse-runs` (keep the result of a run already in `--out` with the same scenario and binary: for
analysis or report changes), `--alone` (each run from power-up, see "Common starts" in [scenarios.md](scenarios.md)), `--inertia <factor>` and `--start-us <us>` (e.g. 1.0007 and 7: the same runs, none should fail).
Report: `out/phased/report.md` (one line per run, one column per phase), `summary.json`.

`--low-side`: only the runs of a three phase motor with a current sense (773), read by a low-side sense in place of the
inline one, with the [conversion times of an STM32F103](faults.md#low-side) (`low_side` in `tests/phased.yaml`).
`driver.voltage_limit` leaves enough time to measure, and a wrong reading fails the run; `--low-side no-margin` keeps the whole
supply. Off by default; played for the pull requests about the current ([pull-requests.md](pull-requests.md)). These runs have their own reference,
`tests/reference/low_side.json`, to be made again whenever `phased.json` is: `--low-side --no-reference --save-reference
tests/reference/low_side.json`. `no-margin` has none: judged on the fixed limits only, unless `--reference` names one.

`--stm32 f103,g431`: 97 combinations (`stm32` in `tests/phased.yaml`: 34 with a low-side sense, 16 with the inline one or none, 9 with a 6PWM driver, 10 with a stepper, 9 with an I2C, analog or PWM sensor, 19 with a fault; a few of them are not among the ones above) with the STM32 code of the
library, on the simulated processors named: `f103` (and 4 with the software 6PWM), `f446`, `f746`, `g431`, `h723`, `l476`, `esc1` (the B-G431B-ESC1, 16 of its own), or `all`. `shared` plays each one on one processor only. The runs are
named after the processor: `g431/hub-hall-...`. Played for the pull requests that change the STM32 code. `espressif` plays 33 runs on the [simulated ESP32](esp32.md). Their reference, `tests/reference/stm32.json`, has the 602 runs of `all` and these 33, and is to be made
again whenever `phased.json` is (its runs also cover a zero of the current read one step of the ADC away from the one of `dev`): `--stm32 all,espressif --no-reference --save-reference tests/reference/stm32.json`.
