// Shared by targeted_stm32_sensors and targeted_stm32_pwm_input: the lines CHECK, and the signals of the sensors at exact instants.
#pragma once
#include <stdarg.h>
#include "sim_truth.h"
#ifdef GD32F1x0
#define BOARD "GD32F130"
#elif defined(STM32F0xx)
#define BOARD "F072"
#elif defined(STM32G0xx)
#define BOARD "G071"
#elif defined(STM32F1xx)
#define BOARD "F103"
#elif defined(STM32F4xx)
#define BOARD "F446"
#elif defined(STM32F7xx)
#define BOARD "F746"
#elif defined(STM32L4xx)
#define BOARD "L476"
#elif defined(STM32H7xx)
#define BOARD "H723"
#else
#define BOARD "G431"
#endif
#include "other_chips.h"

#ifdef GD32F1x0
static const int A = PB11, B = PF1, C = PC14;  // the halls of a split hoverboard
#else
static const int A = PB4, B = PB5, C = PB8;  // PB4 and PB5: channels 1 and 2 of TIM3, a 16-bit timer
#endif
static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[400], line[600];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s [%s] | %s", ok ? "ok" : "FAIL", name, BOARD, detail);
  Serial.println(line);
}
static void onError(const char* text, int value) {
  check(false, "starts", "the program stops for ever in the error handler of the core: %s (%d)", text, value);
  sim_end();
}
static void waitUntil(double t) { const double d = t - simMcuTime(); if (d > 0) delayMicroseconds((unsigned)(d * 1e6 + 1)); }

// ---------------------------------------------------------------- the signals
static void at(int pin, double t, bool high) { simPinAt(digitalPinToPinName(pin), t, high); }
static long g_n = 0;  // counts of the encoder, or steps of the halls, already given
static double g_end = 0;
static bool a4(long n) { return ((n % 4 + 4) % 4) == 1 || ((n % 4 + 4) % 4) == 2; }
static bool b4(long n) { return ((n % 4 + 4) % 4) >= 2; }
// counts at a steady rate [1/s] from now on (a little later: the edges must be to come)
static void turn(long counts, double rate, int index = 0, long cpr = 0) {
  const double t0 = std::max(simMcuTime() + 5e-6, g_end);
  const int s = counts < 0 ? -1 : 1;
  for (long i = 1; i <= labs(counts); i++) {
    const double t = t0 + i / rate;
    g_n += s;
    at(A, t, a4(g_n));
    at(B, t, b4(g_n));
    if (index) at(index, t, (g_n % cpr + cpr) % cpr == 0);  // one count wide
    g_end = t;
  }
}
static bool hall(long n, int k) {  // sector n -> level of hall k, the order of ELECTRIC_SECTORS of HallSensor
  static const int code[6] = {1, 5, 4, 6, 2, 3};
  return code[(n % 6 + 6) % 6] >> (2 - k) & 1;
}
static void halls(long steps, double rate) {
  const double t0 = std::max(simMcuTime() + 5e-6, g_end);
  const int s = steps < 0 ? -1 : 1;
  for (long i = 1; i <= labs(steps); i++) {
    g_n += s;
    at(A, t0 + i / rate, hall(g_n, 0)); at(B, t0 + i / rate, hall(g_n, 1)); at(C, t0 + i / rate, hall(g_n, 2));
    g_end = t0 + i / rate;
  }
}
static void pulses(double seconds, double hz, double duty) {
  double t = std::max(simMcuTime() + 5e-6, g_end);
  for (const double end = t + seconds; t < end; t += 1 / hz) { at(A, t, true); at(A, t + duty / hz, false); }
  g_end = t;
}
