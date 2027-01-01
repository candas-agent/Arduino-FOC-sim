# Test each pull request of the library

A repository of the library (or a fork) can call this simulator for each of its pull requests. There is nothing to
install and no secret to add: one small file. Each pull request then has a check, *Simulator / simulator / Result*, whose
page shows what the change breaks and fixes compared with `dev`. A second small file, optional, writes a summary in the
pull request.

## The check

`.github/workflows/simulator.yml`:

```yaml
name: Simulator
on:
  pull_request:
    branches: [dev]
    paths: ["src/**", "examples/**"]

permissions:
  contents: read

concurrency:      # a new commit stops the test of the previous one
  group: simulator-${{ github.event.pull_request.number }}
  cancel-in-progress: true

jobs:
  simulator:
    uses: candas-agent/Arduino-FOC-sim/.github/workflows/library-pr.yml@VERSION
```

`VERSION` is a [release](https://github.com/candas-agent/Arduino-FOC-sim/releases) that contains `library-pr.yml` (0.5.0 or
later), or better the full commit of this release, which nobody can move. The tests used are those of this version.

| Input (`with:`) | Default | Meaning |
|---|---|---|
| `end-to-end` | `false` | also the end-to-end suite ([phased.md](phased.md)): about 110 minutes of machine time (160 when the change is about the current: a low-side current sense is played too), on up to 18 machines. A change of the STM32 code plays 16 to 117 end-to-end runs on simulated STM32 in any case |
| `fail` | `true` | the check is red when a test that passes on `dev` fails with the change; `false`: only the report |
| `pr`, `library` | the pull request that starts the workflow | another one: its number, and its repository `owner/name` |

The pull request is merged into `dev` and goes through the examples suite (full series) and the [targeted tests](targeted.md), or only
those that its files can change; how it is judged is in [pull-requests.md](pull-requests.md#what-it-does). When `dev` is newer than the
reference stored with this version, `dev` is played too, and its own differences are not counted against the change.

The report also gives the [size of a few programs](size.md) on an F103 and an Arduino Uno, compared with `dev`. A larger one does not make the check red.

To play the end-to-end suite only on some pull requests, choose them with a label:

```yaml
on:
  pull_request:
    types: [opened, synchronize, reopened, labeled]
# ...
    with:
      end-to-end: ${{ contains(github.event.pull_request.labels.*.name, 'end-to-end') }}
```

A red check is a difference with `dev` on a simulated board, not a judgement: a change can move a result on purpose. It is better not
to make this check *required* to merge.

## The summary in the pull request

`.github/workflows/simulator-comment.yml`, on the default branch of the repository (GitHub starts it from there only):

```yaml
name: Simulator comment
on:
  workflow_run:
    workflows: [Simulator]
    types: [completed]

permissions: {}

jobs:
  comment:
    if: github.event.workflow_run.event == 'pull_request' && github.event.workflow_run.conclusion != 'cancelled'
    permissions:
      actions: read
      contents: read
      pull-requests: write
    uses: candas-agent/Arduino-FOC-sim/.github/workflows/library-pr-comment.yml@VERSION
```

One comment, updated at each commit. A pull request that changes nothing the simulator compiles gets none.

## Pull requests from forks

The code of a pull request is not trusted, and the simulator runs it. So there are two workflows:

- **The check** starts on `pull_request`. For a fork, GitHub gives it a token that can only read, and no secret. Depending on the settings of the
  repository, a maintainer has to approve the run of a new contributor. Do not start it with `pull_request_target`.
- **The comment** can write, so it never downloads or runs the code of the pull request. It finds the pull request from GitHub, not from
  the results, and copies no text of the results: only numbers, known words and names of tests (`suite/pr_result.py`).

The numbers themselves come from a machine that ran the change: as with any test, a pull request written to cheat can show
a green check. The result does not replace a review.

## Skipped jobs

The page of the run lists several skipped jobs `try2` to `try10`: GitHub sometimes gives an ARM machine that cannot run 32-bit
programs, and the test then goes to another one ([phased.md](phased.md#compiled-as-for-a-board)).
