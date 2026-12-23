# [#576](https://github.com/simplefoc/Arduino-FOC/pull/576) fix(commander): guard the fixed-size callback arrays in add()

By stijncarelsbergh. Commit `79047e83f2`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/targeted.md) | 619 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/phased.md) | 1837 | 0 | 0 |

877 of the 877 simulations of the examples give exactly the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

Nothing.

## Files changed

- `src/communication/Commander.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 576 --phased`
