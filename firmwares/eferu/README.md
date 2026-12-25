# EFeru hoverboard firmware on the simulated motors

Runs [EFeru/hoverboard-firmware-hack-FOC](https://github.com/EFeru/hoverboard-firmware-hack-FOC) on two simulated hub
motors with hall sensors, on a PC. The firmware is compiled unmodified: its `main()`, its control interrupt
(`bldc.c`), its command handling (`util.c`) and its generated controller. It is GPL-3.0 and not part of this
repository: download it yourself. Experimental, not run by the test suites.

```
git clone https://github.com/EFeru/hoverboard-firmware-hack-FOC fw
firmwares/eferu/build.sh fw eferu                      # needs g++-multilib (32-bit build, as on the board)
./eferu trace=run.csv J=0.05 mode=1 "@2.5 speed=1000" "@5 speed=0" tend=7
```

`key=value` sets a value at the start, `"@time key=value"` during the run; the keys are listed in `set()` of
`harness.cpp` (serial command, control mode, load, battery, hall and phase faults, power button). Other settings of
the firmware's `config.h`: `-D` flags after the output name of `build.sh`, or an edited copy of the firmware.

The control runs at its rate on the board: 16 kHz per motor, the currents sampled in one PWM period giving the duty
cycles of the next. Forks that measure and control one motor per interrupt, alternately, build with `-DINTERLEAVED`
(duty cycles applied half a period after the sample; `inphase=1`: both timers count in phase, so each motor is only
controlled every other period). The serial command must be on USART2, as in `VARIANT_USART` of the original.
Forks driven by an iBUS radio build with `VARIANT=VARIANT_IBUS build.sh ...`: channels 1 and 2 follow `steer` and
`speed`, the others are set with `ch3=` to `ch14=` (0..1000). TIM2 channel 3, if the fork uses it, is the trace column
`pwm2`.

What is simulated: both motors and their power stages (`sim/model`), phase currents read on the low side MOSFETs, the
battery current through its filter, battery voltage, halls, serial frames, power button and latch. What is not: the
timer and ADC set-up of `setup.c`, interrupt timing, flash, temperature, MOSFET breakdown (the bus voltage can rise
without limit). Each motor has its own half of the battery and capacitor, right when both are loaded alike.
