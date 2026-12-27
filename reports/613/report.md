# [#613](https://github.com/simplefoc/Arduino-FOC/pull/613) Add SIMPLEFOC_DISABLE_MONITOR to compile out monitor()

By KY-google. Commit `95a6a6103c`, tested on 2026-12-27.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/targeted.md) | 673 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/dc018982d0a55a61af308a5053cc092aaf8fa146/docs/tests/low_side.md) | 773 | 0 | 0 |

846 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

Nothing.

## Files changed

- `src/common/base_classes/FOCMotor.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 613 --phased`
