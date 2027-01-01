# [#605](https://github.com/simplefoc/Arduino-FOC/pull/605) open_loop_position example: V command sets the velocity limit

By candas-agent. Commit `8a56a97928`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 0 | 1 |

847 of the 878 tests were not played: their program is the same as with dev, byte for byte, so their result is too.

847 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [angle_openloop](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/angle_openloop.md) | 1 | `angle_openloop/velocity_command` | failed on dev |

## Files changed

- `examples/motion_control/open_loop_motor_control/open_loop_position_example/open_loop_position_example.ino`

Played again on a computer: `python3 suite/upstream_prs.py --prs 605`
