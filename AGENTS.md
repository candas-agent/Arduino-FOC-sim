# Notes for coding agents

Arduino-FOC-sim runs the SimpleFOC library and sketches on a simulated board and motor, and compares a library
version with the stored `dev` reference. Read [README.md](README.md) first; details are in [docs/](docs).

## Layout

- `suite/`: runner (`run_suite.py`), measures, report, build, library fetch, random campaign, upstream PR workflow
- `sim/`: simulated hardware (`hal.cpp`: strong versions of the library's weak hardware functions, faults, monitors),
  Arduino API for the PC (`arduino/`), motor and inverter model (`model/`; battery and MOSFET temperatures:
  [docs/power.md](docs/power.md)), STM32 timer registers (`stm32/`, only for
  `sketches/targeted_stm32`), STM32 processor with its timers, ADC, DMA and interrupts (`stm32/board/`, only for
  `sketches/targeted_stm32_adc`, `_inline`, `_sensors`, `_pwm_input`, `_bus`, `_serial`, `_protect` and `_two_motors`, and for the end-to-end runs `phased.py --board` / `--stm32`, with the code of ST that `suite/stm32core.py` downloads: [docs/stm32.md](docs/stm32.md))
- `sim/chips/`, `suite/avr.py`: Arduino Uno and Mega in the emulator simavr, for the targeted tests `avr_*` ([docs/chips.md](docs/chips.md)); ESP32 calculations: `.github/workflows/esp32.yml`
- `sim/esp32/`, `suite/esp32core.py`: a simulated ESP32, S3, C3 and C6 for the library's own ESP32 code and the PWM drivers of Espressif ([docs/esp32.md](docs/esp32.md)); shared with the STM32: `sim/motor_pins.h`, `sim/duty_time.h`
- `sim/gd32/`, `suite/gd32core.py`: a simulated GD32F130 with the GD32 Arduino core, on the peripherals of `sim/stm32/board` ([docs/gd32.md](docs/gd32.md))
- `tests/`: `examples.yaml` (sketches, wiring), `motors.yaml`, `variants.yaml`, `scenarios.yaml`, `edge_cases.yaml`,
  `calibration.yaml` (start-up routines), `features.yaml` (later examples and modes, read as if written in
  `examples.yaml` / `scenarios.yaml`), `fuzz.yaml`, `reference/dev.json`; `phased.yaml` + `reference/phased.json`:
  the phased suite (`suite/phased.py`, sketch `sketches/phased`, [docs/phased.md](docs/phased.md)); `reference/special.json`: its option
  `--special` (faults, trapezoid, characterisation, endurance)
- `suite/targeted.py`, `tests/targeted.yaml`, `sketches/targeted*`: short cases on one calibration or calculation each,
  judged against the true state of the model, no stored reference ([docs/targeted.md](docs/targeted.md))
- `suite/program_size.py`, `sketches/size/`: flash and RAM of small programs on an F103 and an Uno, compiled with the real cores, not run ([docs/size.md](docs/size.md))
- `sketches/`: feature and edge-case sketches of this repository; `selftest/`: tests of the tool; `docs/`
- `.github/workflows/library-pr.yml`, `library-pr-comment.yml`, `suite/pr_result.py`: called by the repository of the library for each of
  its pull requests ([docs/check-each-pr.md](docs/check-each-pr.md)); `github.*` is then the repository of the library, not this one

## Rules

- The library and its examples are not in this repository: they are downloaded at run time (cache in `.cache/`).
  Never edit that downloaded copy to make a test pass; to test a library change, point `--lib` at a branch, a commit
  or a local checkout. Examples are compiled as they are; a feature test that needs other code is a sketch in
  `sketches/` (one feature each), declared with `source: suite` in `tests/examples.yaml`.
- No hand-written thresholds: a scenario is compared with the stored reference (`tests/reference/dev.json`, dev on
  the same scenario) plus the absolute limits of `scenarios.yaml`. After adding or changing scenarios, or after a
  deliberate change of dev, regenerate it:
  `./run_tests.sh --series full --no-reference --save-reference tests/reference/dev.json`.
  Phased suite: `python3 suite/phased.py --no-reference --save-reference tests/reference/phased.json` (about 40 min
  on 4 cores).
- The suite looks for library bugs only, not usage mistakes, physical limits of a motor or sensor, or poor tuning
  of the scenarios. Before calling a failure a bug, show it is none of those (true motor values, gains from them,
  same failure on other sensors or tunings); relax a check only for a limit shown that way, and document it in
  `docs/phased.md` or the scenario. A limit (current, voltage, speed) that does not hold is a bug even with a poor
  setting.
- A reported library bug stays in the suite with `known_bug: "<issue>: <what happens>"`; it does not fail the suite.
- Public repository: English only; no private links or names.

## Adding things

- A new test, or code of the library that becomes played: its line in `docs/coverage.yaml`, then `python3 suite/coverage.py --write`
  ([docs/coverage.md](docs/coverage.md)); the self-tests fail when a test is in no entry
- A new example or family of targeted tests: its name in `tests/stable.yaml` too. Nothing of [docs/stable.md](docs/stable.md) goes away without the owner's
  decision (`python3 selftest/test_stable.py`)
- Scenario, reply checks (`expect`, `expect_range`), injected faults (`sim:` steps), `compare`, long runs:
  [docs/scenarios.md](docs/scenarios.md)
- Another sketch or your own code (wiring, `defines`, Arduino-FOC-drivers folders):
  [docs/adapting.md](docs/adapting.md)
- A fault or variant: a model value read with `C("<key>", default)` in `sim/hal.cpp` (or `sim/model/plant.h`), an
  entry in `tests/variants.yaml`, a line in the table of [docs/faults.md](docs/faults.md)

## Running

```
./run_tests.sh                                   # quick series, dev
./run_tests.sh --series full                     # everything (~8 min on 4 cores)
./run_tests.sh --filter 'edge_hub_hall/*'        # some scenarios; --list to see them
./run_tests.sh --lib pull/123                    # another version: branch, pull/N, owner/repo@<full sha>, local path
python3 suite/targeted.py                        # targeted tests (a few minutes on 4 cores)
python3 suite/program_size.py --lib dev+pull/123  # flash and RAM on an F103 and an Uno, compared with dev
python3 suite/upstream_prs.py --prs 123          # a pull request merged into dev, report and table (docs/pull-requests.md)
python3 selftest/run_selftests.py                # tests of the tool
python3 selftest/test_targeted.py                # tests of the targeted tests
python3 selftest/test_program_size.py            # tests of the size of the programs
python3 selftest/test_upstream_prs.py            # tests of the table of pull requests
python3 suite/replays.py 123                     # page that replays what this pull request changes (docs/replays.md)
python3 selftest/test_replays.py                 # tests of the replays
python3 suite/coverage.py --lib dev              # the list of what is covered is complete
python3 selftest/test_docs.py                    # links of the documentation, a page for each test
```

Report: `out/report.md` (one line per test, summary at the end), `out/details.md` (measures, plots). See
[docs/report.md](docs/report.md).

## Traps

- Results are bit-identical for the same compiler and flags (`suite/build.py`): the stored reference was made with
  `g++-13`; another compiler can shift values slightly.
- An x86 PC hides what an ARM processor does (a negative float converted to unsigned gives 0): on GitHub the three suites are
  compiled as for an STM32 (`--build stm32`, or `stm32-nofpu` for a processor without FPU, [docs/phased.md](docs/phased.md)), or on a simulated STM32 (`--board f103`, `g431`..., [docs/stm32.md](docs/stm32.md)).
- `micros()` costs 1 us of simulated time per call: without it, loops that wait on `micros()` never end.
- Examples marked `arch: 32` are built as 32-bit code (needs `g++-multilib`).
- Library versions before v2.3 have another hardware API (`SIM_HWAPI_V22`, detected in `suite/build.py`).
- Commands sent at the same time: their replies come after the last one; space them (0.05 s) when a reply is checked.
- The perfect board gives exact zeros (current readings, flux): a failure there may not show on hardware
  ([docs/faults.md](docs/faults.md)).

## Before a pull request

Run `python3 selftest/run_selftests.py`, `python3 suite/targeted.py` and `./run_tests.sh` (quick series); regenerate the reference if scenarios
changed, and say so in the pull request.
- GitHub minutes: open a pull request as a draft and push as often as needed, it only gets the short tests. Mark it ready when it is finished: the long self-tests and
  the special runs are played then. A new push cancels the runs of the one before, and a merge does not test again what its pull request has tested
  (`.github/actions/tested`). Several changes that need new references go in one branch, with one rebuild.
