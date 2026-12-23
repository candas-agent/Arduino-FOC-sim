# Open pull requests of simplefoc/Arduino-FOC

39 pull requests, each merged into dev `ae7b3add93` and compared with it on the simulator: 11 ❌ breaks, 7 ✅ fixes, 12 ✅ same as dev, 9 ➖ not testable here.

Click a result for the details, a column title for its meaning. The numbers are tests: one cause can fail hundreds of them.

| <a href="https://github.com/candas-agent/Arduino-FOC-sim/blob/dev/docs/pull-requests.md#pull-request" title="its title; the number opens it on GitHub: discussion and code">Pull request</a> | <a href="https://github.com/candas-agent/Arduino-FOC-sim/blob/dev/docs/pull-requests.md#result" title="breaks, fixes, fails differently, same as dev, not testable here (see below); the link opens the report">Result</a> | <a href="https://github.com/candas-agent/Arduino-FOC-sim/blob/dev/docs/pull-requests.md#breaks" title="how many tests pass on dev and fail with the change, for each suite">Breaks</a> | <a href="https://github.com/candas-agent/Arduino-FOC-sim/blob/dev/docs/pull-requests.md#fixes" title="how many tests fail on dev and pass with the change, for each suite">Fixes</a> |
|---|---|---|---|
| [#602](https://github.com/simplefoc/Arduino-FOC/pull/602) stm32 findtimer: allow inverted channel usage | [❌ breaks](pr-602.md) | 2 targeted |  |
| [#598](https://github.com/simplefoc/Arduino-FOC/pull/598) Commander: parse once, improve parsing | [❌ breaks](pr-598.md) | 1 end-to-end |  |
| [#597](https://github.com/simplefoc/Arduino-FOC/pull/597) Share timestep value for all of move<wbr>() and loop<wbr>FOC() | [❌ breaks](pr-597.md) | 185 examples<br>67 targeted<br>476 end-to-end | 7 end-to-end |
| [#581](https://github.com/simplefoc/Arduino-FOC/pull/581) fix<wbr>(open loop): store the signed shaft velocity in angle<wbr>Openloop<wbr>() | [❌ breaks](pr-581.md) | 6 end-to-end |  |
| [#577](https://github.com/simplefoc/Arduino-FOC/pull/577) fix<wbr>(hall sensor): initialise the state and don't fake a rotation at start-up | [❌ breaks](pr-577.md) | 45 examples<br>48 end-to-end | 9 end-to-end |
| [#575](https://github.com/simplefoc/Arduino-FOC/pull/575) fix<wbr>(current sense): compare current magnitudes, not signed values | [❌ breaks](pr-575.md) | 2 end-to-end |  |
| [#536](https://github.com/simplefoc/Arduino-FOC/pull/536) fix: Hybrid<wbr>Stepper: center around supply voltage | [❌ breaks](pr-536.md) | 2 examples |  |
| [#529](https://github.com/simplefoc/Arduino-FOC/pull/529) Avoid reevaluating arguments in _<wbr>round, _<wbr>constrain, _<wbr>sign. | [❌ breaks](pr-529.md) | 148 examples<br>126 targeted<br>774 end-to-end |  |
| [#488](https://github.com/simplefoc/Arduino-FOC/pull/488) Fix issue with angle wrap-around | [❌ breaks](pr-488.md) | 1 targeted |  |
| [#469](https://github.com/simplefoc/Arduino-FOC/pull/469) Fix hall sensor velocity estimation | [❌ breaks](pr-469.md) | 9 examples<br>3 end-to-end | 5 end-to-end |
| [#400](https://github.com/simplefoc/Arduino-FOC/pull/400) [WIP] Esp32 I2S-based current sense (adc) driver | [❌ breaks](pr-400.md) | **does not compile**<br>251 examples<br>583 targeted<br>1404 end-to-end |  |
| [#606](https://github.com/simplefoc/Arduino-FOC/pull/606) tune<wbr>Current<wbr>Controller<wbr>(): restore motor status on refused bandwidth, Lq for the d gain | [✅ fixes](pr-606.md) |  | 1 example |
| [#605](https://github.com/simplefoc/Arduino-FOC/pull/605) open_<wbr>loop_<wbr>position example: V command sets the velocity limit | [✅ fixes](pr-605.md) |  | 1 example |
| [#591](https://github.com/simplefoc/Arduino-FOC/pull/591) Return failure value on i2c read errors | [✅ fixes](pr-591.md) |  | 1 targeted |
| [#579](https://github.com/simplefoc/Arduino-FOC/pull/579) fix<wbr>(magnetic sensor i2c): mask and shift the left-aligned LSB bits correctly | [✅ fixes](pr-579.md) |  | 1 targeted |
| [#574](https://github.com/simplefoc/Arduino-FOC/pull/574) fix<wbr>(current sense): check the polarity of the channel that was just relabelled | [✅ fixes](pr-574.md) |  | 1 example<br>2 targeted |
| [#573](https://github.com/simplefoc/Arduino-FOC/pull/573) fix<wbr>(current sense): swap the measured currents, not a variable with itself | [✅ fixes](pr-573.md) |  | 1 example<br>32 targeted |
| [#472](https://github.com/simplefoc/Arduino-FOC/pull/472) Fix stepper motor low side current sensing (draft) | [✅ fixes](pr-472.md) |  | 1 example |
| [#604](https://github.com/simplefoc/Arduino-FOC/pull/604) Lowside<wbr>Current<wbr>Sense: wait for the first ADC conversion before calibrating the offsets | [✅ same as dev](pr-604.md) |  |  |
| [#601](https://github.com/simplefoc/Arduino-FOC/pull/601) Preliminary port to HALv2 | [✅ same as dev](pr-601.md) |  |  |
| [#599](https://github.com/simplefoc/Arduino-FOC/pull/599) Add optional dq voltage vector limiter (limit_<wbr>voltage_<wbr>vector) | [✅ same as dev](pr-599.md) |  |  |
| [#595](https://github.com/simplefoc/Arduino-FOC/pull/595) _<wbr>isset: compare integers as integers (overloads) | [✅ same as dev](pr-595.md) |  |  |
| [#584](https://github.com/simplefoc/Arduino-FOC/pull/584) fix<wbr>(hall sensor): read direction inside the critical section in get<wbr>Velocity<wbr>() | [✅ same as dev](pr-584.md) |  |  |
| [#583](https://github.com/simplefoc/Arduino-FOC/pull/583) fix<wbr>(foc utils): restore the FLT_<wbr>MIN guard in _<wbr>atan2() | [✅ same as dev](pr-583.md) |  |  |
| [#582](https://github.com/simplefoc/Arduino-FOC/pull/582) fix<wbr>(magnetic sensor pwm): scale the pulse<wbr>In() timeout with the PWM frequency | [✅ same as dev](pr-582.md) |  |  |
| [#580](https://github.com/simplefoc/Arduino-FOC/pull/580) fix<wbr>(trapezoid commutation): non-centred modulation produced no output for Uq &lt; 0 | [✅ same as dev](pr-580.md) |  |  |
| [#578](https://github.com/simplefoc/Arduino-FOC/pull/578) fix<wbr>(magnetic sensor spi): the data mask must not be a static local | [✅ same as dev](pr-578.md) |  |  |
| [#576](https://github.com/simplefoc/Arduino-FOC/pull/576) fix<wbr>(commander): guard the fixed-size callback arrays in add<wbr>() | [✅ same as dev](pr-576.md) |  |  |
| [#570](https://github.com/simplefoc/Arduino-FOC/pull/570) Fix typos and stale documentation comments (comments/docs only) | [✅ same as dev](pr-570.md) |  |  |
| [#524](https://github.com/simplefoc/Arduino-FOC/pull/524) Fix potential undefined behavior in sin/cos | [✅ same as dev](pr-524.md) |  |  |
| [#603](https://github.com/simplefoc/Arduino-FOC/pull/603) ESP32: support ESP-IDF 6 (arduino-esp32 4.x) in the MCPWM and LEDC drivers | [➖ not testable here](pr-603.md) |  |  |
| [#594](https://github.com/simplefoc/Arduino-FOC/pull/594) STM32F1: re-enable the injected ADC interrupt after each conversion | [➖ not testable here](pr-594.md) |  |  |
| [#593](https://github.com/simplefoc/Arduino-FOC/pull/593) library.json: complete manifest, so that it can be published to the Platform<wbr>IO registry | [➖ not testable here](pr-593.md) |  |  |
| [#590](https://github.com/simplefoc/Arduino-FOC/pull/590) Reject RP2040 3-PWM pins sharing a compare channel (draft) | [➖ not testable here](pr-590.md) |  |  |
| [#586](https://github.com/simplefoc/Arduino-FOC/pull/586) Add Phoque-series example setup | [➖ not testable here](pr-586.md) |  |  |
| [#585](https://github.com/simplefoc/Arduino-FOC/pull/585) stm32: fix ADC build for STM32G0 | [➖ not testable here](pr-585.md) |  |  |
| [#554](https://github.com/simplefoc/Arduino-FOC/pull/554) stm32_<wbr>adc_<wbr>utils: make constexpr some functions, add _<wbr>OPAMP_<wbr>internal_<wbr>channel_<wbr>to_<wbr>ADC | [➖ not testable here](pr-554.md) |  |  |
| [#546](https://github.com/simplefoc/Arduino-FOC/pull/546) stm32: do not declare ADC interrupts unless using SIMPLEFOC_<wbr>STM32_<wbr>ADC_<wbr>INTERRUPT | [➖ not testable here](pr-546.md) |  |  |
| [#538](https://github.com/simplefoc/Arduino-FOC/pull/538) docs: add Chinese README translation (README_<wbr>CN.md) | [➖ not testable here](pr-538.md) |  |  |
