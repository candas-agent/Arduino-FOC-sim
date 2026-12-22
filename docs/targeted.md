# Targeted tests

`python3 suite/targeted.py` plays many **short independent cases**, each on **one calibration or one calculation** of
the library, in about 40 s on 4 cores. They complement the end-to-end scenarios (`run_tests.sh`, `suite/phased.py`):
a failure names the function and the wiring, not only its effect on the motion. Nothing else has to be run.

```
python3 suite/targeted.py                                  # simplefoc/Arduino-FOC@dev, every case
python3 suite/targeted.py --lib pull/123                   # another version, compared with dev
python3 suite/targeted.py --lib pull/123 --against none    # without the comparison, twice as fast
python3 suite/targeted.py --filter 'current_sense_3/*'     # some cases (several patterns: separated by commas)
python3 suite/targeted.py --filter 'math/*' -v             # every check, and what the library printed
python3 suite/targeted.py --list
```

On GitHub: *Simulation suite*, *Run workflow*, suite = `targeted`; the report is on the page of the run.
Exit code: 0 no unexpected failure, 1 at least one, 2 nothing could run (e.g. the library does not compile).
Report: `out/targeted/report.md`, one foldable part per family, open when a case fails: one row per case and one column
per step, or, for `math`, one row per function and one column per kind of value; each run is kept in `out/targeted/runs/<case>/`.

## What is in, what is not

The user gives pins to the library, and the library promises to find how they are really connected. The cases connect
the hardware in **every way the library says it corrects**. Not in: user mistakes and broken parts (unplugged hall
wire, short circuit...), which are in [tests/edge_cases.yaml](../tests/edge_cases.yaml).

| family | cases per motor | what varies |
|---|---|---|
| `current_sense_3` | 48 | three sensors: 6 orders x 8 signs |
| `current_sense_2` | 72 | two sensors: on any two legs, in any order (6), 4 signs, given to the library as phases A B, A C or B C |
| `current_sense_stepper` | 8 | both coils of a stepper: 2 orders x 4 signs |
| `current_sense_noise` | 6 | zero offsets found with noisy readings |
| `motor_wires_magnetic` | 12 | 6 orders of the motor wires, magnetic sensor mounted either way round |
| `motor_wires_hall` | 12 | 6 orders of the hall wires, motor wires straight or swapped |
| `encoder_index` | 10 | index position, encoder mounted either way round |
| `start_angle` | 24 | rotor angle at power-up, with a magnetic sensor, an encoder and halls |
| `math` | 5 groups | Clarke, Park, modulation, PID, low-pass filter; no motor |
| `extremes` | 4 groups | functions of `foc_utils`, modulation, PID and filter with extreme values: 0, tiny, huge, infinite, NaN; no motor |
| `integer_macros` | 1 | `_sign`, `_constrain`, `_round` with integers, in a sketch of their own: if they refuse integers, only this case fails |
| `sensors` | 4 groups | position and speed computed by `HallSensor` (with and without interrupts), `Encoder` (with and without index) and `Sensor` (14 bit angle, as the magnetic sensors) from known pulses and angles; no motor |

Not covered yet: current sense of a hybrid stepper, low-side current sense.

## How a case is judged

Against the **true state of the simulated motor**, never against a stored run, so there is no reference to
regenerate. **The run stops at the first wrong check**: what follows would only measure the consequences.

- *Current sense*: the sensor alignment is skipped (true values given), so that only the current sense is tested. The
  three amplifiers have different zeros. After `init()` and after the alignment every measured phase must read 0 at rest; then a voltage
  is put on each leg in turn, and every measured phase must read its own true current, with its sign; then, rotor
  held, the true torque current must follow a target of each sign.
- *Sensor alignment*: direction, then the electrical angle the library computes with the zero it found against the
  true one, at rest and turning both ways (0.15 rad; hall sensors: half a sector more), and the true speed.
- *Math*: against the textbook formula in double precision, on a grid that holds every sector limit, 0 and 2 pi, and
  a point on each side of them. All the checks of a group run.

- *Extreme values*: **fails** when an input that has a right answer gets a wrong one, when a number does not fit in the
  integer it is converted to (the result then depends on the processor: the PC may be right and the board wrong), on a
  read outside a table, and when one bad input stays in a controller (its output is still not a number after 2000 normal
  ones). What comes out for an input without a right answer (NaN, infinity), or for one call only, is listed under
  *Noted* in the report and is not a failure. For these cases the library is compiled with run-time checks of the tables
  and conversions (`arch: checked`).

- *Sensors*: a described shaft moves step by step at an exact speed; its pulses reach the interrupt functions at their
  exact time and `update()` / `getVelocity()` are called as `loop()` does. Situations: usual, slow, standstill (also for
  two hours), reversal, vibration on the limit between two positions, zero crossing, overflow of `micros()` while moving
  and at standstill, fast and slow loop, high speed, 6000 turns each way, index (first pass, pulses lost, reversal),
  one failed reading, one invalid hall state. **Fails** when the position is not the one of the shaft, or when the speed
  is wrong once the sensor has received what it needs. Not judged, because no sensor can know it: the speed just after a
  start or a reversal, or between two pulses while the shaft slows down. Limits of the classes, not tested: more than
  0.2 turn between two calls (angle sensors), a loop slower than the hall steps without interrupts, vibration with an encoder read
  on one edge only (`Quadrature::OFF` counts it as movement), 2^31 encoder counts. These cases are compiled for 32 bits
  (`arch: "32"`, package `g++-multilib`): `long` and the clock overflow as on the boards.

One ADC step of noise is put on the current readings, as on any real board: with none, a measured phase reads exactly
0 at times, which the library takes for a phase that is not measured. That defect has its own check in `math/clarke`.

## Comparison with dev

The same cases are played on dev in the same run (`--against`, dev by default; nothing more when dev is the tested
library): no stored reference. ✅→❌ passed on dev and fails now, ❌→✅ the reverse, one symbol: same result. A known bug
only excuses the checks that fail on dev too.

## Changing the cases

[tests/targeted.yaml](../tests/targeted.yaml): motors, families and their axes; a new value in an axis is a new case.
`columns` says which checks each step of
the report holds. A new check goes in [sketches/targeted](../sketches/targeted/targeted.ino) or
[sketches/targeted_math](../sketches/targeted_math/targeted_math.ino). A bug of the library that is already known is
listed under `known_bugs` with the check it breaks: it is shown, and does not fail the run. Before that, show it is
one: the same case passes with the suspected line corrected.

`python3 selftest/test_targeted.py` breaks the library on purpose in 16 places
([selftest/mutants_targeted.yaml](../selftest/mutants_targeted.yaml)); the targeted tests must see each one.
