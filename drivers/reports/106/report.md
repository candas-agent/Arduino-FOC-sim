# [#106](https://github.com/simplefoc/Arduino-FOC-drivers/pull/106) TLE5012B: validate the safety word the driver already reads

By jajmangold. Commit `bf2e889f0d`, tested on 2026-12-30.

- Merges into dev `1f67e02e68`: yes
- Compiles: not compiled in the simulator
- Played with the main library, dev `ae7b3add93`; only the tests that use what it changes

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/encoders/tle5012b/README.md`
- `src/encoders/tle5012b/STM32TLE5012B.cpp`
- `src/encoders/tle5012b/STM32TLE5012B.h`
