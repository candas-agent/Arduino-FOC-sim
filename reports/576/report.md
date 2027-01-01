# [#576](https://github.com/simplefoc/Arduino-FOC/pull/576) fix(commander): guard the fixed-size callback arrays in add()

By stijncarelsbergh. Commit `79047e83f2`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 0 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Monitoring and commands](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_serial.md) | 1 | `serial/command_list` | Commander::add() does not count the room left: the 21st command is written over the names of the first ones, which do not answer any more, and over the number of commands (fixed by simplefoc/Arduino-FOC PR 576) |

## Files changed

- `src/communication/Commander.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 576 --phased`
