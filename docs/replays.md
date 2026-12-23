# Replay of a pull request

A web page that shows the tests a library pull request breaks or fixes: the wheel, the speed, the current and what the
library prints, on `dev` beside `dev` with the change. Example: <https://candas-agent.github.io/Arduino-FOC-sim/pr/529/>.
The pages are made one by one, for a pull request worth showing.

The page only shows what was recorded: the same program, scenario and simulated board as in the
[report of the pull request](pull-requests.md), at the same commits. It is the same on every computer or phone, and
nothing of the library runs in the browser.

## Make a page

**On GitHub:** Actions tab, *Replay a pull request*, *Run workflow*, and the number of the pull request. It must have been
tested by *Upstream pull requests* in the last 90 days. The button needs write access to the repository. After a few
minutes the page is at `https://<owner>.github.io/<repository>/pr/<number>/`; the address is also on the page of the run.
**It is public.** A second run replaces the page.

In a fork, turn GitHub Pages on after the first run: Settings, Pages, *Deploy from a branch*, branch `replays`, folder
`/ (root)`.

**On a computer:**

```
python3 suite/upstream_prs.py --prs 123 --phased    # the report, needed first
python3 suite/replays.py 123                        # the page: out/site/pr/123/index.html, opens from the disk
```

`--no-end-to-end` leaves the end-to-end tests out.

## What it shows

- One test for each group of the report, the one the report names. *(1 of 52)*: 52 tests of this group change.
- The step in progress: what the library says it is doing during the start-up, then the commands of the scenario, with the
  phase for an end-to-end test. Choose one to go there.
- 100 values per second: the mean speed and the highest current of each 10 ms. A shorter effect does not show.
- The likely cause, when [pr-causes.yaml](pr-causes.yaml) has one for this commit: written by an AI, not a result of the
  simulator. A cause added later shows after a new run. And a link to the results, when they are on the site.
- Tests without a motor (a calculation, a reading) are not listed. When no other test changes, no page is made.

## How it works

`.github/workflows/replay.yml` takes the last report, plays its tests on a 32-bit ARM machine, compiled as for an STM32 like
the suites ([phased.md](phased.md)), then writes the page in the folder `pr/<number>` of the branch `replays`, and
nothing else there. To remove a page, delete its folder.

The machine that plays runs the code of the pull request: it has no write access, and the next one reads what it recorded
as data only. The page itself is [replay/index.html](../replay/index.html).
