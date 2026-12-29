# The simulated STM32

For the targeted tests `stm32_current_sense*` ([docs/targeted.md](targeted.md#stm32_adc)), the simulated board is not only a motor driver
and sensors: it is an STM32, at the level of its registers. What runs on it is what runs on a real board, unchanged:

- a sketch: driver, `LowsideCurrentSense`, `getPhaseCurrents()`;
- the library, with its files of `hardware_specific/stm32`;
- the drivers of ST (HAL and LL) and the pin tables of the STM32 Arduino core, version 2.7.1, downloaded the first time
  into `.cache/` ([suite/stm32core.py](../suite/stm32core.py), about 40 MB). In this copy each register becomes an object that tells the
  simulator when it is read or written; nothing else changes.

Three boards: STM32F103RE, STM32G431CB (generic) and B-G431B-ESC1, each with and without the build flag `SIMPLEFOC_STM32_ADC_INTERRUPT`.
The programs are 32-bit ones, for the addresses of the peripherals. With `--build stm32` they need a real ARM machine: `qemu-user` puts
the stack of the program at these addresses, and the test then says that they are not free. The other suites do not use any of this.

## What is simulated

[sim/stm32/board/mcu.cpp](../sim/stm32/board/mcu.cpp), written from the reference manuals of ST (RM0008 for the STM32F103, RM0440 for the
STM32G4), not from the library:

- **timers**: up and centre-aligned counting, prescaler, preloaded registers, repetition counter, update event and `UDIS`, trigger output,
  gated slave, PWM outputs with their dead time;
- **ADC**: regular and injected sequences, sampling and conversion times, start by a timer, an injected sequence that interrupts a
  regular one, flags, calibration;
- **DMA** of the ADC results on the STM32G4, and **interrupts** of the ADC and of the DMA;
- **time taken by the program**: 17 cycles for each access to a register and 24 for the entry in an interrupt. With these, the first
  result is read about 1 us after the start of the interrupt on an STM32G431 at 170 MHz, as counted on the instructions of the compiled code.

A register or a function that the code uses and that is not simulated is a failed check (`mcu_unsupported`), never a silent pass.

## What is not

- The other STM32 families, the motor (the currents are given), the noise and the accuracy of the ADC, the settling of the
  amplifiers.
- The exact time of each instruction: a defect that needs two events within a few cycles can be missed.
- Two points the manuals leave open or contradict, taken as real boards behave: the counter and its direction can be written while a
  centre-aligned timer is stopped; the repetition counter starts again at an update held back by `UDIS`.

## Adding a board

An entry in `BOARDS` of `suite/stm32core.py` (family, variant folder, defines, files of the HAL). Another family also needs its
ADC in `mcu.cpp`: registers, trigger numbers, channels.
