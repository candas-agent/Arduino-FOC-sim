# The Arduino cores

The code of a processor in SimpleFOC stands on the Arduino core of this processor. A new version of the core can break the library without any change
in it. So the simulated processors use the real code of the cores, each at an exact version:

| Core | What is used here | Versions |
|---|---|---|
| [STM32](https://github.com/stm32duino/Arduino_Core_STM32) | all its code for timers, ADC, pins, buses and serial port, and the HAL of ST | 2.7.1 by default, 3.1.0 |
| [ESP32](https://github.com/espressif/arduino-esp32) | the PWM drivers of ESP-IDF; the Arduino functions are imitated | ESP-IDF 5.5.1, the one of the core 3.3 |
| [AVR](https://github.com/arduino/ArduinoCore-avr) | the whole program of the Uno and Mega | the one of Ubuntu, 1.8.6 |
| [GD32](https://github.com/CommunityGD32Cores/ArduinoCore-GD32) | its code for the GD32F130 | commit of 2025-09-06, it has no release |

To play the tests of the STM32 with the other version of its core:

```
STM32_CORE=3.1.0 python3 suite/targeted.py --filter 'stm32_*' --against none
```

## When a core publishes a release

```
python3 suite/frameworks.py
```

lists the last release of each core next to the last one looked at, and ends with code 1 if one is new. The workflow *Arduino cores* does it every Monday,
and, when started by hand, plays the tests of the STM32 with the newest version known here. Then:

1. read what changed in the files used here;
2. add the version (`CORES` in [suite/stm32core.py](../suite/stm32core.py)) and play the tests with it: a test that passes with the old version and fails with the new
   one is a bug of the library, of the core, or of this simulator;
3. a bug of the library goes in the [list of known bugs](known-bugs.yaml), with `core: 3` in [tests/targeted.yaml](../tests/targeted.yaml) if it only
   appears there;
4. write the release in `FRAMEWORKS` of [suite/frameworks.py](../suite/frameworks.py).

## What was found with the last releases

- STM32: `STM32HWEncoder` of Arduino-FOC-drivers does not compile with the core 3 ([pull request 104](https://github.com/simplefoc/Arduino-FOC-drivers/pull/104) corrects that).
- STM32, in the core itself, without effect: for the G0, G4 and H7, `uart_get_clock_source_freq()` always gives 0, as `#if defined(UART_CLOCKSOURCE_PCLK1)` tests a value of an
  enumeration. The division by 0 that follows gives 0 on these processors, and the right divider is kept.
- ESP32: the core 4.0.0 stands on ESP-IDF 6.1, where the constants `SOC_MCPWM_...` used by the library no longer exist: its MCPWM driver cannot compile, on the ESP32, S3 and
  C6. Its copy of the private structures of ESP-IDF (`mcpwm_private.h`) is out of date too. So the tests stay with the core 3.3.
- The AVR core 1.8.7 and 1.8.8 only change the class `String`.
