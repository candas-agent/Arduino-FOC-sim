# [#615](https://github.com/simplefoc/Arduino-FOC/pull/615) Fix feed-forward current accumulation, single-eval DC PID clamping, and limit safety in loopFOC()

By AdoHaha. Commit `aa6e732f0a`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/targeted.md) | 1177 | 0 | 2 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/low_side.md) | 773 | 0 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Feed-forward, open loop, stop and limits](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_torque_loop.md) | 1 | `torque_loop/feed_forward` | loopFOC() adds feed_forward_current.q to the current set by move() and keeps the sum: with several loopFOC() for one move() (motion_downsample, or a move() called less often) it is added again each time, up to current_limit plus the feed-forward |
| targeted | [Monitoring and commands](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_serial.md) | 1 | `serial/bad_limits` | Commander, `MLC` and `MLU` (current and voltage limit) take a negative value: the controllers then give their limit whatever the error, a motor asked to stand still gets a torque. `nan` is taken too: there is no limit any more |

## Files changed

- `src/common/base_classes/FOCMotor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 615 --phased`
