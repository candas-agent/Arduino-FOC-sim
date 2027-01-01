# Perfect board or faults

By default every test runs on a **perfect** board, motor and sensors: no dead time, no noise, exact current
readings, sensors exactly where they should be. This makes results exact and repeatable, but a few bugs only show
because the values are exactly zero or exactly equal. For example, the sensorless MXLEMMING test fails on `dev`
because the observer flux starts at exactly 0 and `_atan2(0, 0)` returns NaN. On a real board, current sense noise
hides this bug. **A failure seen only on the perfect board may not show on real hardware.** The report shows which
variants pass ("not on: ...").

Imperfections come in two ways:
- **Variants** ([tests/variants.yaml](../tests/variants.yaml)) run a whole test again on an imperfect motor or board. In
  the full series, every generated test also runs on each variant (columns of the report).
- **Injected faults**: `sim:` steps of a scenario change something at a given time, such as losing a hall edge or
  dropping the supply. The report lists them after the test description ("injected: ...").

What can be set, per element. Variant values go under `model:` in a variant or in a scenario's `override:`. Fault
values go in a `sim:` step.

| Element | Variant / model value | Injected fault (`sim:` step) |
|---|---|---|
| Inverter (PWM driver) | `td` dead time [s], `tsw` extra switching delay [s], per leg (half-bridge) `dta` / `dtb` / `dtc` extra dead time [s] and `dsa` / `dsb` / `dsc` edge shift [s per period, + = less high side time], `tasym` unequal dead times of every leg [s] (the high side turns on that much earlier, the low side that much later), `coss` capacitance of the phase node [F], `qboot` charge of the bootstrap diode [C], `vf` diode drop [V], `rds` MOSFET resistance [Ohm], `pwm` frequency [Hz]; 6PWM driver: `six_pwm_software: 1` dead time made by the code instead of the timer | |
| Supply | `vbus` [V]; `pin_vbus`: the pin where the low-side sensing reads the bus voltage divided by `vbus_div` (10); bus capacitor `cbus` [F], battery and its protection board: [power.md](power.md) | `vbus=<V>`: supply change; `battery_open=1/0`: battery unplugged / plugged back |
| MOSFETs | `heat: 1` losses and temperatures: [power.md](power.md) | |
| Stepper motor (`stepper: 1`) | `R`, `L` per coil, `kt` torque constant, `det` detent torque [N m], `pp`, `J`, `B`, `tc`, `th0`; `scale:` multiplies R, L, kt, det | `coil_open=a/b/none`: coil unplugged; `load=<N m>` |
| Motor | `R`, `L` (or `Ld` / `Lq`), `kv`, `pp`, `J`, `B`, `tc`, `ts` / `vs` (breakaway friction); `scale:` multiplies R, L, kv against the values in the sketch (variants with `models:` apply to one motor model only); `cog` / `ncog` / `cogph` cogging torque [Nm], waves per mechanical turn, phase (two more waves: `cog2`..., `cog3`...); `h5` / `h7` back-EMF harmonics; `lsat` / `isat` magnetic saturation (flux lower by the fraction `lsat` at `isat` A; far above, 10 % of the inductance is left); `ed` / `eq` eddy currents (fraction of the inductance of each axis behind them) and `fe` / `feq` their corner frequency [Hz], `ed2` / `eq2` / `fe2` / `feq2` a second, faster part (peak of the current after each PWM edge); `th0` start angle; `wire_a` / `wire_b` / `wire_c` motor phase (0, 1, 2) connected to this leg of the driver | `load=<N m>`: braking load torque |
| Current sense (inline) | `cs_noise` [A sd], `cs_gain_err`, `cs_off` [A] (phase A), `cs_shift` [V] (every phase, after the start-up), `cs_gain` [V/A], `cs_bits` ADC resolution (12 by default; variants 10 and 16), `cs_vref`; wiring: `pin_cs_a` / `pin_cs_b` / `pin_cs_c` (phase C measured too) = the pin that reads this leg, `cs_inv_a` / `cs_inv_b` / `cs_inv_c` amplifier inputs reversed, `cs_zero_a` / `cs_zero_b` / `cs_zero_c` [V] zero of the amplifier away from the middle, from power-up | |
| Current sense (low side, three phase motor) | same values, and `ls_tsamp` sampling time [s], `ls_tconv` time between the conversions of two phases [s] (0: all at once), `ls_settle` time constant of the amplifier [s], `ls_off` reading while the low side is off [A], `mon_ls_err` error that raises the event `lowside_window` [A]: [below](#low-side) | |
| Hall sensors | `hea` / `heb` / `hec` placement errors, `hjit` edge jitter [electrical deg]; `hall_swap0: 1` wires A and B swapped from power-up | `hall_drop=<n>`: next n edges lost; `hall_swap=ab/bc/ca/none`: wires swapped; `hall_open=a/b/c/none`: wire unplugged |
| Encoder | `ppr` lines per turn (must match the sketch: the encoder_resolution sketch is built with 500, 2048 and 16384), `enc_index` index position [turn]; `sensor_rev` mounted the other way round (counts down going forward) | |
| Magnetic sensor | `mag_offset` sensor reading at power-up, rotor at its start angle [turn] (default 0.1; 0.8-1 turn found [#121](https://github.com/simplefoc/Arduino-FOC/issues/121)); `mag_ecc` off-centre magnet, once-per-turn angle error [rad], phase `mag_ecc_ph`; `sensor_rev` mounted the other way round (angle falls going forward) | |
| Magnetic sensor on I2C | `i2c_chip` 1 AS5600, 2 AS5048B, 3 MT6701; `i2c_hz` bus clock until the sketch sets it; `i2c_timeout` [s] of a blocked bus; `i2c_sda_low` clock pulses that free a chip holding SDA low, `i2c_scl_low: 1` clock line held low | `i2c_lost=<n>`: next n readings not answered; `i2c_stuck=1/0`: bus held low / free |
| Magnetic sensor, analog | `an_lo` / `an_hi` ADC counts at the start and end of the turn, `an_bits` ADC, `an_noise` [counts sd], `an_us` time of a reading [us] | |
| Linear hall sensors | `pin_lin_a` / `pin_lin_b` pins, `lin_pp` pole pairs in front of them, `lin_deg` electrical degrees between them, `lin_mid_a` / `lin_mid_b` counts without a magnet, `lin_amp_a` / `lin_amp_b` size of the waves [counts]; `an_bits`, `an_noise`, `an_us` as above | |
| Magnetic sensor, PWM | `mp_freq` [Hz], `mp_total` / `mp_min` / `mp_max` clocks per period, at the start and at the end of the turn | `pwm_lost=<n>`: next n pulses missing; `pwm_late=<us>`: next interrupt served late |
| Second bus | `spi_bus: 1`: the SPI sensor is on the bus the sketch declares itself; a second `TwoWire` has its own I2C chip, with its zero at `mag_offset_2` [turn] (0.35) | |
| Around the sketch | `pin_step` / `pin_dir` step and direction pins, `step_hz` pulses per second (1000); `adc_<pin>` what `analogRead` gives on any other pin [counts]; `pin_led`: a light, printed as `[led] on` / `off` in the log | `hand=<rad/s>`: a hand turns the shaft at this speed, whatever the motor does (0: holds it); `steps=<n>`: n pulses, backwards if negative; `amps=<a>,<b>,<c>`: currents given to the current sensors [A] |
| MCU timing | `loop_us` duration of one `loop()` [us], `calc_us` time between the reading of the sensors and the new duty cycles, part of `loop_us` [us] (examples and phased suites: 0.6 x `loop_us`, `calc_part` in [tests/scenarios.yaml](../tests/scenarios.yaml); 0 in the targeted tests), `micros_us` cost of a `micros()` call in `setup()` and in waiting loops (in `loop()` it is free, see [false alarms](false-alarms.md); `clock_free=1`: free in `setup()` too, up to 50 readings at the same instant; the search of an index then no longer works), `start_us` the board starts so much later [us], and once more between `setup()` and the first `loop()`, `micros_start` clock at power-up [us] (32-bit builds: wrap-around) | `loop_pause=<s>`: one late `loop()` |
| Simulation | `model_div` model steps per PWM period (48; 8 for long runs), `seed` noise seed | |

Monitors on the true model state, per scenario (`monitors:`): `i_max` / `i_t` phase current limit and duration,
`i_max_setup` (during `setup()`), `w_max` speed limit, `vbus_max` bus voltage limit [V] (needs `cbus`); NaN duty cycle or model state always fails.

<a name="low-side"></a>
## Low-side current sense: time to measure

`LowsideCurrentSense` on a three phase motor reads a shunt under each low side MOSFET. The current of a phase goes through
its shunt only while its low side is on, and the higher the duty cycle, the shorter that time. The simulated ADC:

- samples from the middle of the PWM period on, when the three low sides are on, one phase after the other (`ls_tsamp`,
  `ls_tconv`). The library reads the result of the last complete set, whenever it asks: the reading is up to one PWM
  period old, and new duty cycles start at the next period, as with a timer on a board;
- sees the amplifier settle after the low side has turned on, and go back to 0 A once it is off (`ls_settle`).
  `ls_off`: another value when off, for a board that measures the voltage of the MOSFET itself.

By default sampling and settling take no time (perfect board): only a low side that is not on at all gives a wrong reading.
Times of an STM32F103 with its ADC at 10.7 MHz, as the library sets it (1.5 cycles of sampling, 14 per conversion):
`ls_tsamp: 0.14e-6`, `ls_tconv: 1.31e-6`; the settling depends on the amplifier (0.3e-6 is an estimate).

When the error of a reading made by the library is above `mon_ls_err` (5 % of the full scale by default, 0 to switch it off),
the event `lowside_window` is raised and the test fails. This is mostly a setting to correct, not a library bug: with two
conversions to wait for, keep `driver.voltage_limit` below `(1 - 2 * pwm_frequency * (2 * ls_tconv + ls_tsamp)) *
voltage_power_supply` (0.89 of the supply at 20 kHz with the times above).

Not simulated: the choice of the timer event that starts the ADC (each MCU has its own code), and the noise of the switching.
