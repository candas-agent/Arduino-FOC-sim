# [#606](https://github.com/simplefoc/Arduino-FOC/pull/606) tuneCurrentController(): restore motor status on refused bandwidth, Lq for the d gain

By candas-agent. Commit `abe480d92c`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/README.md) | 877 | 0 | 1 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/targeted.md) | 619 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/phased.md) | 1837 | 0 | 0 |

875 of the 877 simulations of the examples give exactly the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [commander_cs_encoder](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/commander_cs_encoder.md) | 1 | `commander_cs_encoder/tune_current_only_lq` | failed on dev |

## Files changed

- `src/common/base_classes/FOCMotor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 606 --phased`
