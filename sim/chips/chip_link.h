// What the sketches targeted_chip_numbers and targeted_avr_motor send to the computer that emulates their chip. Included after SimpleFOC.h.
// Arduino Uno and Mega: through registers that nothing else uses, no serial port, so no time and little memory (sim/chips/avr_runner.cpp).
// ESP32: on its serial port.
#pragma once
#ifdef __AVR__
#include <avr/pgmspace.h>
#define SIM_USE GPIOR0  // number of the case, chosen by the runner
static void sim_put(char c) { GPIOR2 = c; }
#else
static int sim_use = 0;  // one program for all the cases
#define SIM_USE sim_use
static void sim_put(char c) { Serial.write(c); }
#endif
static void sim_text_P(const char* s) { for (char c; (c = pgm_read_byte(s)); s++) sim_put(c); }
#define sim_text(s) sim_text_P(PSTR(s))
static void sim_hex(float x) {  // the exact value of the chip
  uint32_t u;
  memcpy(&u, &x, 4);
  sim_put(' ');
  for (int8_t k = 28; k >= 0; k -= 4) { const uint8_t d = u >> k & 15; sim_put(d < 10 ? '0' + d : 'A' - 10 + d); }
}
static void sim_function_P(const char* name, const float* x, uint8_t n) {
  sim_text("# FUNCTION ");
  sim_text_P(name);
  for (uint8_t k = 0; k < n; k++) sim_hex(x[k]);
  sim_put('\n');
}
#define sim_function(name, ...) do { const float x_[] = {__VA_ARGS__}; sim_function_P(PSTR(name), x_, sizeof x_ / 4); } while (0)
static void sim_end() { sim_text("DONE\n"); for (;;) {} }
