# [#76](https://github.com/simplefoc/Arduino-FOC-drivers/pull/76) Fixes long register packet handling and synchronization issues in the binary stream layer; makes reads non-blocking and robust to partial frames.

By ecarjat. Commit `b2e4a8854d`, tested on 2026-12-30.

- Merges into dev `1f67e02e68`: yes
- Compiles: not compiled in the simulator
- Played with the main library, dev `ae7b3add93`; only the tests that use what it changes

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/comms/SimpleFOCRegisters.cpp`
- `src/comms/SimpleFOCRegisters.h`
- `src/comms/streams/BinaryIO.cpp`
- `src/comms/streams/BinaryIO.h`
- `src/encoders/tle5012b/STM32TLE5012B.cpp`
