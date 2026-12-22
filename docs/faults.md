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
| Inverter (PWM driver) | `td` dead time [s], `tsw` extra switching delay [s], per leg (half-bridge) `dta` / `dtb` / `dtc` extra dead time [s] and `dsa` / `dsb` / `dsc` edge shift [s per period, + = less high side time], `vf` diode drop [V], `rds` MOSFET resistance [Ohm], `pwm` frequency [Hz] | |
| Supply | `vbus` [V] | `vbus=<V>`: supply change |
| Stepper motor (`stepper: 1`) | `R`, `L` per coil, `kt` torque constant, `det` detent torque [N m], `pp`, `J`, `B`, `tc`, `th0`; `scale:` multiplies R, L, kt, det | `coil_open=a/b/none`: coil unplugged; `load=<N m>` |
| Motor | `R`, `L` (or `Ld` / `Lq`), `kv`, `pp`, `J`, `B`, `tc`, `ts` / `vs` (breakaway friction); `scale:` multiplies R, L, kv against the values in the sketch (variants with `models:` apply to one motor model only); `cog` / `ncog` cogging torque; `h5` / `h7` back-EMF harmonics; `th0` start angle; `wire_a` / `wire_b` / `wire_c` motor phase (0, 1, 2) connected to this leg of the driver | `load=<N m>`: braking load torque |
| Current sense (inline) | `cs_noise` [A sd], `cs_gain_err`, `cs_off` [A] (phase A), `cs_gain` [V/A], `cs_bits` ADC resolution (12 by default; variants 10 and 16), `cs_vref`; wiring: `pin_cs_a` / `pin_cs_b` / `pin_cs_c` (phase C measured too) = the pin that reads this leg, `cs_inv_a` / `cs_inv_b` / `cs_inv_c` amplifier inputs reversed, `cs_zero_a` / `cs_zero_b` / `cs_zero_c` [V] zero of the amplifier away from the middle, from power-up | |
| Hall sensors | `hea` / `heb` / `hec` placement errors, `hjit` edge jitter [electrical deg]; `hall_swap0: 1` wires A and B swapped from power-up | `hall_drop=<n>`: next n edges lost; `hall_swap=ab/bc/ca/none`: wires swapped; `hall_open=a/b/c/none`: wire unplugged |
| Encoder | `ppr` lines per turn (must match the sketch: the encoder_resolution sketch is built with 500, 2048 and 16384), `enc_index` index position [turn]; `sensor_rev` mounted the other way round (counts down going forward) | |
| Magnetic sensor | `mag_offset` sensor reading at power-up, rotor at its start angle [turn] (default 0.1; 0.8-1 turn found [#121](https://github.com/simplefoc/Arduino-FOC/issues/121)); `mag_ecc` off-centre magnet, once-per-turn angle error [rad], phase `mag_ecc_ph`; `sensor_rev` mounted the other way round (angle falls going forward) | |
| MCU timing | `loop_us` duration of one `loop()` [us], `micros_us` cost of a `micros()` call, `micros_start` clock at power-up [us] (32-bit builds: wrap-around) | `loop_pause=<s>`: one late `loop()` |
| Simulation | `model_div` model steps per PWM period (48; 8 for long runs), `seed` noise seed | |

Monitors on the true model state, per scenario (`monitors:`): `i_max` / `i_t` phase current limit and duration,
`i_max_setup` (during `setup()`), `w_max` speed limit; NaN duty cycle or model state always fails.
