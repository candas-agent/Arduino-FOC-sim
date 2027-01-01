# False alarms

A test that fails on a change that does nothing wrong is a bug of this tool. This page says how they are looked for, what was
found, and how a result is read because of it.

## Changes that must break nothing

[selftest/harmless.yaml](../selftest/harmless.yaml) holds 8 changes of the library that a motor cannot feel: one reading of the clock
more or less in each loop, a start 15 ms later, a longer alignment, a later zero of the current sense, another rounding in the PID
and in the filter, an exact cosine. They are played like the pull requests, on the same machines:

```
python3 suite/upstream_prs.py --prs harmless              # all of them (add --phased for the end-to-end runs)
python3 suite/run_suite.py --lib dev+harmless/start_later  # one, on the examples
```

or, on GitHub, the workflow *Upstream pull requests* with `harmless` as pull requests. Every failure is a false alarm.

Result on 2027-01-01:

| Tests | Played | Over a limit | Only a measure moved |
|---|---|---|---|
| examples, 8 changes | 7024 | 1, a random sequence (corrected, see below) | 0 |
| targeted, 8 changes, without those of a simulated processor | 7120 | 0 | 0 |
| end-to-end, 1 run out of 12, 4 changes | 612 | 0 | 2 |
| end-to-end, 99 runs with an observer or Hall sensors, 8 changes | 792 | 0 | 20, all with the exact cosine (corrected, see below) |
| end-to-end, 192 runs with the other sensors, the exact cosine | 192 | 0 | 0 |
| sensorless runs of the simulated B-G431B-ESC1, 4 changes | 12 | 0 | 2 |

So no false alarm on a limit is left in what was played. A measure moves by chance in about one end-to-end run in 700, a few for
the whole suites: this is where the 20 of the rule below comes from. Not played with these changes: the other runs on a simulated
processor.

With the exact cosine, the current of the hub motor at a target of 0 kept 7 mA instead of 4, in 20 runs at once. No motor feels that: at
a target of 0 the margin is now 5 mA (`abs_iq_zero` in [tests/scenarios.yaml](../tests/scenarios.yaml)), and these 20 runs pass.

## The time does not depend on the number of readings of the clock

Until version 0.7 each `micros()` took 1 µs of simulated time. One reading more or less, or a start a few milliseconds later, then moved
all the instants inside the loops that follow: the PWM and the sensors were seen at other instants, and every number of every run
changed a little. Since 0.8:

- in `loop()`, reading the clock takes no time. The duration of `loop()` was already a setting (`loop_us`). Only the first 50 readings at the
  same instant are free, so that a loop that waits on the clock still sees it advance;
- the [targeted tests](targeted.md) turn the motor in their own loop, called from `setup()`, where a reading still costs 1 µs. At the top speed, where this moves the angle of the
  observer by several degrees, the clock is free there too (`clock_free` in [tests/targeted.yaml](../tests/targeted.yaml));
- `loop()` starts on a whole multiple of 0.1 s, whatever the duration of `setup()`.

Three ways to get fewer false alarms were compared on 83 examples with 6 harmless changes, without playing anything again, and with the
10 bugs put on purpose:

| | False alarms, of 498 | Bugs seen |
|---|---|---|
| before | 14 | 10 of 10 |
| fixed time | 6 | 10 of 10 |
| margin measured on 7 slightly different runs of dev (already used) | 3 | 10 of 10 |
| the sensitive tests taken away | 0 | 9 of 10, and 35 tests of 83 lost |
| fixed time and measured margin, what is used now | 0 | 10 of 10 |

## Two kinds of failure

- **A limit**: overcurrent, a motor that does not reach its target or turns at the wrong speed, a wrong current, a wrong reply, a
  crash, an endless loop, a wrong value of a function. Each test has its own limits, whatever dev does. Every bug of
  dev in the [list of known bugs](known-bugs.yaml) is seen this way: dev is judged without any comparison.
- **A measure that moved away from the one of dev**: the ripple, the overshoot or the settling time is more than its margin away from
  dev, and every limit is held. That says that something changed, not that it is wrong.

A change of a few microseconds is enough for the second kind in a few runs: a light rotor stops between two other edges of its
encoder, an observer takes over at another angle. So in the table of the pull requests:

| What fails | How many runs | Result |
|---|---|---|
| a limit, in one run or more | any | ❌ breaks |
| only measures compared with dev | more than 20 in all the suites | ❌ breaks: the change does act on the control |
| only measures compared with dev | 1 to 20 | a remark in the report; the change is not said to break anything |

Checked on 2027-01-01, before this rule was adopted:

- of the 18 open pull requests that *broke* something, 16 still do. The other two were [604](https://github.com/simplefoc/Arduino-FOC/pull/604)
  (2 runs: it waits 10 ms more at the start) and [609](https://github.com/simplefoc/Arduino-FOC/pull/609) (1 run: an overshoot of 15.5 % for 10.8 %);
- those whose effect is real only by comparison move 38 to 736 runs, more than 20;
- the 10 bugs put on purpose in the library ([selftest/mutants.yaml](../selftest/mutants.yaml)) each exceed a limit in the short series already.

What this rule can hide: a defect that only makes a measure a little worse, in a handful of runs. It is in the report, as a remark.

A single suite played on a computer (`run_tests.sh`) still shows each of them as failed, with the value of dev next to it: there is
nobody else to compare with.

## What is played again before it counts

- A test that fails only by a measure is played three more times, with an inertia and a start that differ by next to nothing. It
  passes if one of them passes; over a limit, two of them must pass ([suite/spread.py](../suite/spread.py)).
- The sequences of random commands (`fuzz`) can be chaotic: the current of a hub motor runs away, or not, depending on the exact
  start, with dev as well: dev has this overcurrent in 1 to 4 starts out of 20 in 7 of these 40 sequences. And a sequence that dev
  passes 20 times out of 20 (16) fails when the last digit of the PID moves, then passes 20 other starts. So a sequence that fails by
  an overcurrent alone is played 20 times, and counts if it fails clearly more often than dev: 9 times at least when dev never does.
- A crash, a stopped run and an overcurrent anywhere else are never forgiven.

Found a false alarm? Open an issue with the number of the pull request and the name of the test.
