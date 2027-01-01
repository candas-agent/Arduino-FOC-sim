# Reading the report

`out/report.md` (also on the workflow run page) has one line per test: what it does, a link to its definition, one
column per motor / board variant, and the reason of a failure in one sentence:

| Result | Meaning |
|---|---|
| pass | same behaviour as the reference (within 10 %) |
| **FAIL** | worse than the reference, or a health check failed: the version under test changed something |
| **DOES NOT COMPILE** | this sketch, or a library file it needs, does not compile: nothing ran. Counted as failed, even for a known bug |
| *known bug* | a library bug already listed (`known_bug` and `known_bugs` in [tests/](../tests)), still there; does not fail the suite. "fixed?" when it passes. Another check that fails, one with its own limit that dev passes (never settled, monitor, limit, wrong reply), counts as failed |
| *ref fails* | the reference version fails it too (e.g. under a variant it cannot handle): not a regression |

**When something does not compile**, the report starts with the compiler errors, each one once (`file:line: error`), and
the full messages folded below. A library file that does not compile is left out: the tests that do not need it still
run (e.g. the encoder tests when `HallSensor.cpp` is broken). The run fails even if no test needs the file.

**When a run is stopped before its end**, the reason says where: the phase that was running and the time. The phases
finished before keep their measures; the later ones are not judged. Three cases: *frozen* (an endless loop: 10 s of
processor time without any simulated time passing), *stuck* (one `loop()` call lasts more than 30 simulated seconds) and
*too slow* (the real time limit, `--timeout`: 300 s, phased suite 600 s).

At the end, a summary counts the scenarios passed, failed, known bugs and failing on the reference too; each
number links to the list of its scenarios (also on the GitHub run page and at the end of the command's output).

Each cell links to `details.md`: the measures of each phase and a plot of the true speed / angle / current.

## How a test passes

A scenario = a sketch + a motor + a variant + commands over time ([tests/scenarios.yaml](../tests/scenarios.yaml)). Most
are generated: every example x motor x setpoint profile of a matrix entry, on the perfect board and motor (quick and
full series) and on each imperfect variant ([tests/variants.yaml](../tests/variants.yaml): cogging, back-EMF harmonics,
motor values different from the sketch, hall errors, dead time, slow MCU, current sense errors; full series only).
Each command opens a phase, measured on the true model state: settling time, rise time (10 to 90 %, current steps only), overshoot, steady-state error, ripple,
current ripple; the steady state starts at the end of the rise, when the signal stays within the range it keeps during the last part
of the phase; in angle mode the move between two holds (error of 0.15 rad at most, and of half the move at most: a small move that is not
made is a failure). The current is read once per ms, always at the start of a PWM period, as a current sense does: its
value there is the mean one, so the current ripple shows what the control does and not the ripple of the PWM itself.

A scenario fails on: a monitor (over-current, over-speed, NaN), `setup()` not ready, the sketch printing "failed" or
"error", a reply not matching its `expect`, a phase that never settles, an absolute limit, or a measure worse than
the reference (`tests/reference/dev.json`, dev on the same scenario) by more than 10 % plus a small floor. No
threshold is written by hand. When the reference run failed itself, its measures are not a reference (a motor that did not turn has
no ripple): only the monitors and the limits count, and a run that meets them is a pass.

A current step lasts a few milliseconds, so the current is also recorded every 20 us during the 50 ms after each command
(`fine.csv`), for its rise and settling times. Its margins are the range that dev itself covers, or a small resolution (`abs_iq`,
`abs_iq_zero` for a target of 0, `iq_loops` in [tests/scenarios.yaml](../tests/scenarios.yaml)). The settling times of a speed or
an angle have the same kind of margin, at least two samples of the trace.

Some runs depend on details: one more `micros()` in the library moves everything after it by 1 us, and a rotor stops on the other
side of a hall edge. So the reference holds what dev covers when it is a little varied, and a scenario that fails
is played again with three more variations. What fails only by comparison with dev is not a failure when it passes once, what fails a
limit when it passes twice: the scenario is a pass with a note.
These replays also change the time of the calculations by 2 to 3 us, and with a PWM sensor they start up to 0.8 ms later (its pulses come every
1.09 ms).
A check that dev itself fails in 3 or more of its 7 runs says nothing on a single run (never a crash or a monitor such as the overcurrent): the
scenario is played 20 times with other starts, and it fails when this version fails clearly more often than dev (Fisher's exact test, 1 chance in 1000).
The note gives both numbers.
([suite/spread.py](../suite/spread.py), [phased.md](phased.md)).

**Reproducible:** no random input (fixed seeds), the same compiler and flags give bit-identical results; the workflows
pin `g++-13` on Ubuntu 24.04, the compiler of the stored reference.
