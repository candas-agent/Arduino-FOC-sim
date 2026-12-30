# [#93](https://github.com/simplefoc/Arduino-FOC-drivers/pull/93) convert SimpleFOCRegisters from singleton to namespace to save memory when unused

By Moddingear. Commit `15cec355d4`, tested on 2026-12-30.

- Merges into dev `1f67e02e68`: yes
- Compiles: not compiled in the simulator; boards: **1 of 11 fail**: Test compile (arduino:avr:nano, - name: arduino:avr , - examples/drivers/simplefocnano/simplefocn...
- Played with the main library, dev `ae7b3add93`; only the tests that use what it changes

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/comms/SimpleFOCRegisters.cpp`
- `src/comms/SimpleFOCRegisters.h`
- `src/comms/can/CANCommander.cpp`
- `src/comms/can/CANCommander.h`
- `src/comms/i2c/I2CCommander.cpp`
- `src/comms/streams/PacketCommander.cpp`
- `src/comms/telemetry/SimpleTelemetry.cpp`
- `src/comms/telemetry/Telemetry.cpp`
- `src/comms/telemetry/Telemetry.h`
- `src/comms/telemetry/TeleplotTelemetry.cpp`
- `src/settings/SettingsStorage.cpp`
