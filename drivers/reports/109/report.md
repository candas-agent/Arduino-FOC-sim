# [#109](https://github.com/simplefoc/Arduino-FOC-drivers/pull/109) MXLEMMING observer: recompute flux_linkage when KV_rating changes, fix parameter checks

By candas-agent. Commit `0bec017f02`, tested on 2026-12-30.

- Merges into dev `1f67e02e68`: yes
- Compiles: yes
- Played with the main library, dev `ae7b3add93`; only the tests that use what it changes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/tests/README.md) | 8 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/targeted.md) | 14 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/phased.md) | 76 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/tests/low_side.md) | 76 | 0 | 0 |

3 of the 8 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Sensorless observer](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/tests/targeted_observer.md) | 1 | `observer/mxlemming` | MXLEMMINGObserverSensor computes the flux of the motor in its constructor only: with a KV given later it stays at 0 and update() does nothing, the angle never moves (Arduino-FOC-drivers PR 109) |

## Files changed

- `src/encoders/MXLEMMING_observer/MXLEMMINGObserverSensor.cpp`
- `src/encoders/MXLEMMING_observer/MXLEMMINGObserverSensor.h`
- `src/encoders/MXLEMMING_observer/README.md`

Played again on a computer: `python3 suite/upstream_prs.py --repo simplefoc/Arduino-FOC-drivers --prs 109 --phased`
