# [#605](https://github.com/simplefoc/Arduino-FOC/pull/605) open_loop_position example: V command sets the velocity limit

By candas-agent. Commit `8a56a97928`, tested on 2026-12-28.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/README.md) | 878 | 0 | 2 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| examples | [angle_hall](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_hall.md) | 1 | `angle_hall/gimbal_load/half@dead_time` | failed on dev |
| examples | [angle_openloop](https://github.com/candas-agent/Arduino-FOC-sim/blob/7762738a87469bc1b17025510e2232d365eebd6c/docs/tests/angle_openloop.md) | 1 | `angle_openloop/velocity_command` | failed on dev |

## Files changed

- `examples/motion_control/open_loop_motor_control/open_loop_position_example/open_loop_position_example.ino`

Played again on a computer: `python3 suite/upstream_prs.py --prs 605`
