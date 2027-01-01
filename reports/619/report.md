# [#619](https://github.com/simplefoc/Arduino-FOC/pull/619) Validate AMS SPI responses (even parity, EF precedence), recover ERRFL, and guard startup/drop velocity

By AdoHaha. Commit `17730f2ea9`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 1196 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/phased.md) | 1837 | 0 | 0 |

387 of the 2715 tests were not played: their program is the same as with dev, byte for byte, so their result is too.

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [SPI sensor](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/targeted_read_spi.md) | 1 | `read_spi/two1` | MagneticSensorSPI::read() keeps the mask of the angle bits in a static variable, shared by all the sensors: after a sensor of 12 bits, a sensor of 14 bits loses its two highest bits and gives a wrong angle |

## Files changed

- `src/sensors/MagneticSensorSPI.cpp`
- `src/sensors/MagneticSensorSPI.h`
- `src/sensors/MagneticSensorSPIResponse.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 619 --phased`
