# All the open pull requests in one table

`suite/upstream_prs.py` lists the open pull requests of simplefoc/Arduino-FOC and says for each one what it breaks and
what it fixes compared with `dev`, whether it compiles and whether it still merges. Each one has its own report.
Nothing is written in the pull requests.

## Run it

**On GitHub:** Actions tab, *Upstream pull requests*, *Run workflow*. The button needs write access to the repository;
anyone else can fork the repository, enable the workflows in the Actions tab of the fork, and run it there.

| Input | Meaning |
|---|---|
| `prs` | `open`: all of them; or some numbers: `123,456` (closed ones too) |
| `end_to_end` | also the end-to-end suite ([phased.md](phased.md)): about 110 minutes of machine time for each pull request |
| `again` | test again those that did not change |

The table is on the page of the run (job *Table*); each result in it links to the report of the pull request (jobs
*Report #N*), a page that can be shared as it is. Every day the workflow of the default branch tests what is new. All the pull requests
at once take a few hours, a single one about 20 minutes.

**On a computer** (Linux, macOS or WSL, git 2.38 or later):

```
python3 suite/upstream_prs.py --prs 123             # examples and targeted tests, about 15 min on 4 cores
python3 suite/upstream_prs.py --prs 123 --phased    # and the end-to-end suite
python3 suite/upstream_prs.py                       # all the open ones
```

The table is `out/prs/summary.md`, the reports are in `out/prs/pr-123/`.

## What it does

1. **Merge.** Each pull request is merged into today's `dev`, on the machine of the test. An old one is then judged on its own changes,
   not on what `dev` got since. A conflict in a file the suites compile stops here (*conflict*); in another file (an
   ESP32 driver...) the version of the pull request is taken. One suite can do the same: `--lib dev+pull/123`.
2. **Choice of the tests.** [tests/paths.yaml](../tests/paths.yaml) says which files the suites compile. A change of
   `src/` goes through the three suites; of the library's examples only, the examples suite; of the STM32 drivers only, the
   targeted tests `stm32_*`; of anything else, none (*not testable here*). The same when
   the sketch of those tests does not compile with the change: that says nothing about the change.
3. **Comparison with dev.** *Breaks*: passes on `dev`, fails with the change. *Fixes*: the opposite. *Fails differently*: fails on
   both, but on another check (an error reported sooner, for example); listed in the report only. What fails on both in the same way is not counted. If `dev` moved since the references of [tests/reference](../tests/reference) were stored, `dev` is
   played too (first line of the table) and its own differences are not counted against the pull requests.

A pull request already tested keeps its result until its commit, `dev` or the tests change.

## Reading it

The table has one short line for each pull request; its result links to the report, with the tests that change and why.
The column titles link to these lines:

| Column | Meaning |
|---|---|
| <a name="pr"></a>PR | the pull request on GitHub: discussion and code |
| <a name="title"></a>Title | its title on GitHub |
| <a name="result"></a>Result | breaks, fixes, fails differently, same as dev, not testable here (see below); the link opens the report |
| <a name="breaks"></a>Breaks | how many tests pass on dev and fail with the change, for each suite |
| <a name="fixes"></a>Fixes | how many tests fail on dev and pass with the change, for each suite |
| <a name="suite"></a>Suite | examples: the examples of the library on a simulated motor; targeted: one function at a time ([targeted.md](targeted.md)); end-to-end: start-up, then every control mode ([phased.md](phased.md)) |
| <a name="played"></a>Played | how many tests of this suite ran |
| <a name="merge"></a>Merge | whether it still merges into today's dev |
| <a name="compiles"></a>Compiles | in the simulator, then for each family of boards (the library's own checks on GitHub) |

- One cause can fail hundreds of tests: the report groups them and shows one of each group. The number says how
  wide the effect is, not how serious.
- *Breaks* is a difference with `dev` on a simulated board, not a judgement: a change can move a result on purpose. The
  report of each suite shows what was measured.
- *Boards* in the line *Compiles* of a report is the result of the library's own checks on GitHub, which compile it for each family of
  boards; the simulator compiles the common code only. A check that fails on `dev` or on several pull requests is
  marked *not only here*.
