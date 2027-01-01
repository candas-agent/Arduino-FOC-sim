# What does not change from one version to the next

Scripts, workflows and links can rely on what is on this page. From version 1.0 on, something listed here only changes:

- with a new **major** version (2.0), or
- by an addition: a new option, a new test, a new field of a file. An addition is not a change.

Before 1.0 the same rule is on trial: an exception is announced in the notes of the [release](https://github.com/candas-agent/Arduino-FOC-sim/releases). The list is in
[tests/stable.yaml](../tests/stable.yaml), and the self-tests fail when something of it goes away ([selftest/test_stable.py](../selftest/test_stable.py)).

## The commands and their options

| Command | Options |
|---|---|
| `./run_tests.sh` | `--lib`, `--drivers`, `--series quick` or `full`, `--filter`, `--against`, `--no-reference`, `--build`, `--out`, `--jobs`, `--timeout`, `--plots`, `--list` |
| `python3 suite/targeted.py` | `--lib`, `--drivers`, `--against`, `--filter`, `--build`, `--out`, `--jobs`, `--timeout`, `--list` |
| `python3 suite/phased.py` | `--lib`, `--drivers`, `--filter`, `--no-reference`, `--build`, `--low-side`, `--stm32`, `--special`, `--out`, `--jobs`, `--timeout`, `--list` |
| `python3 suite/upstream_prs.py` | `--prs`, `--repo`, `--phased`, `--again`, `--out` |

The ways to name a library (`dev`, `pull/123`, `dev+pull/123`, `owner/repo@branch`, a folder...) are those of [adapting.md](adapting.md#another-library-version).
The other options are those of the workflows of this repository: they can change at any time.

**Exit code** of the three suites:

| Code | Meaning |
|---|---|
| 0 | no test failed (the known bugs of `dev` do not count) |
| 1 | a test failed, or the library does not compile |
| 2 | nothing was played: a wrong option, a library that is not found, an error of the simulator. It says nothing about the library |

## The result: `verdicts.json`

Each suite writes this file in its output directory (`out/`, `out/targeted/`, `out/phased/`). It has the same form for the three:

```json
{
 "format": 1,
 "suite": "examples",
 "build": "computer",
 "library": {"repo": "simplefoc/Arduino-FOC", "ref": "dev", "sha": "ae7b3add93b7..."},
 "counts": {"pass": 814, "fixed": 0, "known bug": 48, "fails on dev too": 16, "fail": 0},
 "tests": {
  "velocity_hall/gimbal_load/step": {"verdict": "pass", "why": ""}
 }
}
```

`suite` is `examples`, `targeted` or `end-to-end`. The verdicts:

| Verdict | Meaning |
|---|---|
| `pass` | as it must be |
| `fixed` | passes, and fails on `dev` |
| `known bug` | fails because of a bug of `dev` that is [already listed](https://candas-agent.github.io/Arduino-FOC-sim/bugs/) |
| `fails on dev too` | fails, as on `dev`: not a change |
| `fail` | fails: the version under test changed something, or does not compile |

`why` is for a person: its words can change. `format` goes up by one when a field or a verdict goes away or changes its meaning. When a run ends with code 2 there is no file.

The reports (`report.md`, `details.md`), the other files (`results.json`, `summary.json`), the plots and the references are not in this promise.

## The names of the tests

A name starts with its group: `velocity_hall` in `velocity_hall/gimbal_load/step`, `current_sense_3` in the targeted tests, `phased/hub-hall...` end to end. The groups
keep their names, and a group that goes away is written in `tests/stable.yaml` with the reason and the version. The rest of a name (motor, targets, variant) can change with
a version; the limits of a test and its verdict on `dev` can too, when a test gets better.

## The workflows that other repositories call

`library-pr.yml` and `library-pr-comment.yml` ([check-each-pr.md](check-each-pr.md)): their names, their inputs and the default values. A repository that calls a version by its
tag or its commit keeps the tests of that version.
