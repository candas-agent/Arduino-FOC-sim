# [#595](https://github.com/simplefoc/Arduino-FOC/pull/595) _isset: compare integers as integers (overloads)

By Candas1. Commit `6352dbfc56`, tested on 2026-12-26.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compiling (esp32:esp32:esp32doit-devkit-v1), Test compiling (esp32:esp32:esp32s3)

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/targeted.md) | 673 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/e71ff9dd439074db77329512dd23809eeb42c912/docs/tests/low_side.md) | 773 | 0 | 0 |

846 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

Nothing.

## Files changed

- `src/common/foc_utils.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 595 --phased`
