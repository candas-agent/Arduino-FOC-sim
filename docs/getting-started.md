# Test a pull request: start here

You have a pull request of SimpleFOC, or a branch of yours, and you want to know whether it breaks something. No board, no motor, and
nothing to know about this simulator.

## 1. Maybe it is already done

The open pull requests are in [one table](https://candas-agent.github.io/Arduino-FOC-sim/): what each one breaks and fixes. The table is made by hand from
time to time, so look at the commit at the top of the report.

## 2. In a browser, with nothing to install

1. [Fork this repository](https://github.com/candas-agent/Arduino-FOC-sim/fork) (a free GitHub account is enough, and the runs are free because the fork is public).
2. In your fork, open the **Actions** tab and accept to enable the workflows.
3. Choose **Upstream pull requests** on the left, then **Run workflow**. Write the number of the pull request in `prs`, for example `583`, untick
   *Also the end-to-end suite* for a first answer, and start it.
4. About 25 minutes later, the page of the run shows the result, and *Report #583* the details.

For a branch that is not a pull request: **Simulation suite**, **Run workflow**, and `library` = `your-name/Arduino-FOC@your-branch`.

## 3. On your computer

Linux, or Windows with [WSL](https://learn.microsoft.com/windows/wsl/install), on an x86 processor. On Ubuntu or Debian:

```
sudo apt-get install -y git g++ g++-multilib python3-venv
git clone https://github.com/candas-agent/Arduino-FOC-sim
cd Arduino-FOC-sim
python3 -m venv .venv && . .venv/bin/activate
pip install -r requirements.txt
```

Then one command:

| You want | Command | Time on 4 cores |
|---|---|---|
| a first look at a pull request | `./run_tests.sh --lib dev+pull/583` | 1 min |
| everything it breaks and fixes | `python3 suite/upstream_prs.py --prs 583` | 15 min |
| the same for your own copy of the library, as it is on your disk | `./run_tests.sh --lib ../Arduino-FOC --series full` | 8 min |

The library is downloaded for you; nothing is written on GitHub.

## Read the result

- **same as dev**: every test played gives the same verdict as without the change.
- **fixes**: tests that fail on `dev` pass with the change.
- **breaks**: tests that pass on `dev` fail with the change. Open the report: each group of tests has one example, what was measured, and a link that
  says in simple words what the test does.
- **not testable here**: the change is in code that the simulator does not play ([what is covered](coverage.md)).
- *known bug*: already there on `dev`, not the fault of the change ([the list](https://candas-agent.github.io/Arduino-FOC-sim/bugs/)).

It breaks something, is it true? A change can move a result on purpose, and a simulator can be wrong. Play the test alone, on `dev` and with the change, and compare the two plots
in `out/details.md`:

```
./run_tests.sh --series full --filter 'velocity_hall/gimbal_load/step' --lib dev+pull/583
```

If you think that the simulator is wrong, [open an issue here](https://github.com/candas-agent/Arduino-FOC-sim/issues/new) with the number of the pull request and the
name of the test: a false alarm is a bug of this tool.

## Then

- A check in each pull request of a repository, by itself: [check-each-pr.md](check-each-pr.md)
- What the tests do: [tests/README.md](tests/README.md). How a test passes: [report.md](report.md)
- Your own sketch, other versions of the library: [adapting.md](adapting.md)
