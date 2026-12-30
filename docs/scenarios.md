# Writing a scenario

Scenarios are YAML files in [tests/](../tests). Two series: `quick` (every push, about a minute) and `full` (by hand, before a release); each scenario says which with `series:`.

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

A known library bug: the same scenario with `known_bug: "<issue>: <what happens>"`. A bug of some checks only, or of many
scenarios, goes in `known_bugs:` of [tests/scenarios.yaml](../tests/scenarios.yaml): `match` (scenarios) and `check` (names of the
checks), another failed check stays a failure; `processor: arm` when it only shows in
[code compiled as for a board](phased.md#compiled-as-for-a-board).

Other checks of a hand-written scenario:
- `expect_range: [low, high]` on a `send` step: the last number of the reply must be within the range (e.g. a
  measured phase resistance read back with `MR`; send `#6` first for 6 decimals);
- `compare: [{measure: ripple_rms, phase: 3, at_most: 0.6, of_phase: 2}]`: a measure of one phase against the same
  measure of another phase of the same run (e.g. calibrated sensor against raw sensor);
- `measure: false`: no motion phase is measured, only the health checks and the replies.

A suite sketch can take build settings from [tests/examples.yaml](../tests/examples.yaml) (`defines: {ENCODER_PPR:
2048}`): one sketch, several examples.

**Start-up routines** ([tests/calibration.yaml](../tests/calibration.yaml)): one test per routine of `initFOC()`, which
must find the right value in the normal case. `check_alignment: true` on a `send` step (e.g. the Commander's `FR`, which
runs `initFOC()` again) or `check_alignment_at_setup: true` on the scenario compares the sensor direction and zero
electric angle that the library printed with the values of the simulated motor and sensor (`alignment_truth` in
[suite/run_suite.py](../suite/run_suite.py): magnetic sensor offset, encoder index position, hall placement, sensor
mounted either way round). Limits `zero_error` / `zero_error_hall` in scenarios.yaml (friction stops the rotor a few
degrees short of the field; hall: half a sector), plus the reference. The encoder index search shows in the same
check (zero angle counted from the index); the current sense alignment is checked with the true current in torque
mode after an amplifier was wired the other way round. The same routines run on the gimbal, hub and drone motors
through the suite sketch `sketches/startup_routines` (built per motor and sensor), with `cases` x `runs` and value
sweeps (`sweep: {key: mag_offset, values: [...]}`, or `scale: true` for a factor of the motor's own value).

**Other files**: [tests/features.yaml](../tests/features.yaml) holds examples, profiles, matrix entries and
scenarios in the same format as `examples.yaml` and `scenarios.yaml` (later examples and the newer control modes);
the suite reads it as if they were written there. A measured phase can also be `quantity: id` (d axis current, e.g.
a feed-forward d current); give it a settling band and a reference tolerance in `override`.

**Long runs**: the model step can be made coarser for one scenario (`override: {model: {model_div: 8}}`, 2.6x
faster, speed within 0.01 rad/s): `full_control_magnetic/long_run` turns for 16 simulated minutes in about a minute.

**Common starts**: scenarios with the same program and the same settings are the same run until their first different command.
This part (start-up of the board included) is simulated once, then the process is copied ([suite/share.py](../suite/share.py),
[sim/shared_start.h](../sim/shared_start.h)). The results are the same bit for bit; `--alone` plays each scenario from power-up,
as a check. So keep the settings of a new scenario equal to those of the others where nothing asks for a change.

**Random campaign** ([tests/fuzz.yaml](../tests/fuzz.yaml), full series): for each seed, a script of random Commander
commands (targets, motion and torque modes, disable / enable) and simulator events (supply drops, load, late loops,
hall faults). Only the health checks apply. A failure is replayed with `--filter 'fuzz/<sketch>/<seed>'`.

**A new motor**: an entry in [tests/motors.yaml](../tests/motors.yaml). **A new variant**: an entry in
[tests/variants.yaml](../tests/variants.yaml). After a deliberate change of `dev`, regenerate the reference:
`./run_tests.sh --series full --no-reference --save-reference tests/reference/dev.json`.
