# All the open pull requests in one table

`suite/upstream_prs.py` lists the open pull requests of simplefoc/Arduino-FOC and says for each one what it breaks and
what it fixes compared with `dev`, whether it compiles and whether it still merges. Each one has its own report.
Nothing is written in the pull requests. The pull requests of simplefoc/Arduino-FOC-drivers have [a table of their own](#the-drivers-library).

## Run it

**On GitHub:** Actions tab, *Upstream pull requests*, *Run workflow*. The button needs write access to the repository;
anyone else can fork the repository, enable the workflows in the Actions tab of the fork, and run it there.

| Input | Meaning |
|---|---|
| `repository` | the main library, or the drivers library |
| `prs` | `open`: all of them; or some numbers: `123,456` (closed ones too) |
| `end_to_end` | also the end-to-end suite ([phased.md](phased.md)): about 110 minutes of machine time for each pull request, 160 if it is about the current |
| `again` | test again those that did not change |

The table is on the page of the run (job *Table*); each result in it links to the report of the pull request (jobs
*Report #N*), a page that can be shared as it is. Both are then published at
<https://candas-agent.github.io/Arduino-FOC-sim/>, next to the replays (`suite/pr_site.py`; a run on some pull requests changes
only these there). Nothing runs by itself: only the button. All the pull requests
at once take a few hours, a single one about 20 minutes.

**On a computer** (Linux or WSL, git 2.38 or later):

```
python3 suite/upstream_prs.py --prs 123             # examples and targeted tests, about 15 min on 4 cores
python3 suite/upstream_prs.py --prs 123 --phased    # and the end-to-end suite
python3 suite/upstream_prs.py                       # all the open ones
python3 suite/upstream_prs.py --repo simplefoc/Arduino-FOC-drivers --phased    # those of the drivers library
```

The table is `out/prs/summary.md`, the reports are in `out/prs/pr-123/`.

## What it does

1. **Merge.** Each pull request is merged into today's `dev`, on the machine of the test. An old one is then judged on its own changes,
   not on what `dev` got since. A conflict in a file the suites compile stops here (*conflict*); in another file (an
   RP2040 driver...) the version of the pull request is taken. One suite can do the same: `--lib dev+pull/123`.
2. **Choice of the tests.** [tests/paths.yaml](../tests/paths.yaml) says which files the suites compile. A change of
   `src/` goes through the three suites; if it is about the current (`current` in the same file: measurement, control, voltage sent to
   the motor), the end-to-end runs that measure the current are played again with a [low-side sense](tests/low_side.md); of the library's examples only, the examples suite, or the targeted tests `utility_examples` for those of `examples/utils`; of the STM32 code only, the
   targeted tests `stm32_*` and 76 [end-to-end runs on simulated STM32](tests/stm32_end_to_end.md), on the families that change (`stm32_boards`), or shared between
   the processors for the code they have in common; of the ESP32 code only, the targeted tests `esp32_*` and 24 end-to-end runs on the [simulated ESP32](esp32.md); of anything else, none (*not testable here*). The same when
   the sketch of those tests does not compile with the change: that says nothing about the change.
   The classes of the current sense, of the 3PWM, 6PWM and stepper drivers and of the I2C, analog and PWM sensors, which call the code of the processor (`stm32_shared`), also play these shared runs, and the 24 of the ESP32.
   The low-side sense has enough time to measure there (`driver.voltage_limit`), so a wrong reading is due to the change and not
   to a setting. The targeted tests `low_side_*` also show what happens without this margin.
3. **Only what can change.** Every program of the examples and end-to-end suites is compiled with `dev` and with the pull request.
   When both are the same byte for byte, its tests are not played: the same program gives the same run, so they get the result of
   `dev`. The report says how many. `--play-same` (*Play also the tests whose program is the same* of the button) plays them all the same
   ([suite/unchanged.py](../suite/unchanged.py)).
4. **Comparison with dev.** *Breaks*: passes on `dev`, fails with the change; also a new failure in a group of independent checks
   (calculations, sensors without a motor) that already fails on `dev`. *Fixes*: the opposite; also a test with several known bugs when
   some of them are gone. *Fails differently*: fails on
   both, but on another check (an error reported sooner, for example); listed in the report only. What fails on both in the same way is not counted, nor an example that `dev` fails
   or passes depending on a few microseconds and passes with the change. If `dev` moved since the references of [tests/reference](../tests/reference) were stored, `dev` is
   played too (first line of the table) and its own differences are not counted against the pull requests.

5. **Size of the programs.** For a change of `src/`: the flash and the RAM of a few small programs on an F103 and an Arduino Uno, with the change and with
   `dev` ([size.md](size.md)). It has its own column and does not enter in *breaks*. `--no-size`: not measured.

A pull request already tested keeps its result until its commit, `dev` or the tests change.

## The drivers library

Same table, same reports, at <https://candas-agent.github.io/Arduino-FOC-sim/drivers/>. What is different:

- Each pull request is merged into `dev` of the drivers library. The main library is the version of `dev` that made the stored
  references, the same for all.
- Only the tests that compile a changed folder are played. The folders are read in the files of the tests (`drivers:`); the page lists them. For
  the end-to-end suite: the SmoothingSensor and the MXLEMMING observer. A change of any other folder (CAN bus, boards,
  processors other than the STM32...) is *not testable here*.
- The targeted tests are compared with `dev` of the drivers library, played in the same run (`--against-drivers`). If this
  `dev` is newer than the one of the references, it is also played in the other suites.
- In [pr-causes.yaml](pr-causes.yaml), the number is written `drivers#110`.

## Likely causes

The tests show what changes, not why. [pr-causes.yaml](pr-causes.yaml) holds the causes found by an AI (Claude) reading the code,
checked by changing it and playing the tests again. They have their own column in the table and their own part in the
report, apart from the results. Each one is tied to the commit it was written for: a new run keeps it as long as the pull
request does not change, and hides it afterwards. A run does not look for new causes.

The same file lists the checks of the library that fail on GitHub whatever the pull request: they are not counted
against it.

## Known bugs of the library

[known-bugs.yaml](known-bugs.yaml) lists the bugs of `dev`, by severity: what happens on the motor, the tests that show it, and the issue or
the pull request at SimpleFOC. The site shows it at <https://candas-agent.github.io/Arduino-FOC-sim/bugs/>. The page is
written again with the table: a bug goes to *Fixed in dev* when its pull request is merged. The severity, the issues and
the new bugs are kept up to date by hand in the file.

## Reading it

The table has one short line for each pull request; its result links to the report, with the tests that change and why.
In both, the name of a suite or of a group of tests links to the description of these tests.

- One cause can fail hundreds of tests: the report groups them and shows one of each group. The number says how
  wide the effect is, not how serious.
- *Breaks* is a difference with `dev` on a simulated board, not a judgement: a change can move a result on purpose. The
  report of each suite shows what was measured.
- *Boards* in the line *Compiles* of a report is the result of the library's own checks on GitHub, which compile it for each family of
  boards; the simulator compiles the common code only. A check that fails on `dev` or on several pull requests is
  marked *not only here*.
