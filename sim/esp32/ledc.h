// The "LED PWM" peripheral of the simulated ESP32, which the library uses when it is asked to (SIMPLEFOC_ESP32_USELEDC) or on a chip
// without motor control PWM: part of mcu.cpp, which includes it once. From the registers alone, as the technical reference manual
// describes them (chapter "LED PWM Controller"):
//
//   timers     two groups of four, count up from 0 to 2^resolution - 1, their clock divided by a number with 8 bits after the point
//   channels   high from the count hpoint, during "duty" counts; a new pair is taken when the timer goes back to 0, once the program
//              has set duty_start (and low_speed_update in the second group)
// Not simulated: the fades (a duty that changes by itself) and the fraction of the duty. Using one is an event mcu_unsupported.
#include "soc/ledc_struct.h"
#include "soc/ledc_periph.h"
#ifdef SIM_ESP32S3
#error "only the LEDC of the first ESP32 is simulated"
#endif
extern "C" { ledc_dev_t LEDC; }
// the driver can take other clocks, and keep them while the chip sleeps
#include "esp_private/esp_sleep_internal.h"
#include "clk_ctrl_os.h"
extern "C" esp_err_t esp_sleep_sub_mode_config(esp_sleep_sub_mode_t, bool) { return ESP_OK; }
extern "C" bool periph_rtc_dig_clk8m_enable(void) { return false; }
extern "C" uint32_t periph_rtc_dig_clk8m_get_freq(void) { return 0; }
extern "C" esp_err_t gpio_sleep_sel_dis(gpio_num_t) { return ESP_OK; }
struct PwmTimer {
  int64_t zero = 0;     // the last time it was at 0 [ticks of HZ / 256]
  int64_t tick = 0;     // one count [the same], 0: stopped
  int64_t all = 0;      // counts of a period
  bool other = false;   // its clock is not the one simulated
};
struct PwmChannel { uint32_t hpoint = 0, duty = 0; bool start = false, asked = false; };
static PwmTimer g_timer[2][4];
static PwmChannel g_channel[2][8];
static int64_t toFine(int64_t h) { return h * 256; }
static int64_t toTicks(int64_t f) { return (f + 255) / 256; }  // the first tick of HZ at or after this instant

static int64_t pwmNext() {
  int64_t n = INT64_MAX;
  for (auto& group : g_timer) for (auto& T : group) if (T.tick) n = std::min(n, toTicks(T.zero + T.all * T.tick));
  return n;
}
static void pwmRun(int64_t now) {
  for (int64_t n; (n = pwmNext()) <= now;)
    for (int g = 0; g < 2; g++) for (int t = 0; t < 4; t++) {
      PwmTimer& T = g_timer[g][t];
      if (!T.tick || toTicks(T.zero + T.all * T.tick) != n) continue;
      T.zero += T.all * T.tick;
      LEDC.int_raw.val |= 1u << (4 * g + t);
      for (int c = 0; c < 8; c++) {
        auto& r = LEDC.channel_group[g].channel[c];
        PwmChannel& C = g_channel[g][c];
        if ((int)r.conf0.timer_sel != t || !C.start) continue;
        C.start = false;
        C.hpoint = r.hpoint.hpoint;
        C.duty = r.duty.duty >> 4;
        r.duty_rd.duty_read = r.duty.duty;
        if (T.other) unsupported("LEDC clock other than 80 MHz");
        if (r.duty.duty & 15) unsupported("fraction of the duty of LEDC");
        if (C.duty && C.hpoint + C.duty > T.all) unsupported("LEDC pulse longer than what is left of the period");
        g_changes++;
      }
    }
}
static bool findSignal(int signal, int& g, int& c) {
  for (g = 0; g < 2; g++) { c = signal - ledc_periph_signal[g].sig_out0_idx; if (c >= 0 && c < 8) return true; }
  return false;
}
static PwmTimer& timerOf(int g, int c) { return g_timer[g][LEDC.channel_group[g].channel[c].conf0.timer_sel]; }
static bool pwmLevel(int signal, int64_t h) {
  int g, c;
  if (!findSignal(signal, g, c)) return false;
  const auto& r = LEDC.channel_group[g].channel[c].conf0;
  const PwmTimer& T = timerOf(g, c);
  if (!r.sig_out_en || !T.tick) return r.idle_lv;
  const int64_t at = (toFine(h) - T.zero) / T.tick;
  const PwmChannel& C = g_channel[g][c];
  return at >= C.hpoint && at < C.hpoint + C.duty;
}
static double pwmDuty(int signal) {
  int g, c;
  if (!findSignal(signal, g, c) || !timerOf(g, c).all) return 0;
  return std::min(1.0, (double)g_channel[g][c].duty / timerOf(g, c).all);
}
static bool pwmForcedLow(int signal) {  // always low, before the inversion that the pin may make
  int g, c;
  return !findSignal(signal, g, c) || !g_channel[g][c].duty;
}
static int64_t pwmNextEdge(int64_t h) {
  int64_t n = pwmNext();
  for (int g = 0; g < 2; g++) for (int c = 0; c < 8; c++) {
    const PwmTimer& T = timerOf(g, c);
    const PwmChannel& C = g_channel[g][c];
    if (T.tick && C.duty) for (int64_t x : {C.hpoint, C.hpoint + C.duty}) { const int64_t e = toTicks(T.zero + x * T.tick); if (e > h) n = std::min(n, e); }
  }
  return n;
}
static void pwmBefore() {
  const int64_t f = toFine(toH(simTime()));
  for (int g = 0; g < 2; g++) for (int t = 0; t < 4; t++) if (g_timer[g][t].tick) LEDC.timer_group[g].timer[t].value.timer_cnt = (f - g_timer[g][t].zero) / g_timer[g][t].tick;
}
static void pwmAfter() {
  const int64_t f = toFine(toH(simTime()));
  if (LEDC.int_clr.val) { LEDC.int_raw.val &= ~LEDC.int_clr.val; LEDC.int_clr.val = 0; }
  LEDC.int_st.val = LEDC.int_raw.val & LEDC.int_ena.val;
  for (int g = 0; g < 2; g++) {
    for (int t = 0; t < 4; t++) {
      auto& r = LEDC.timer_group[g].timer[t].conf;
      PwmTimer& T = g_timer[g][t];
      const bool taken = g == 0 || r.low_speed_update;  // the second group takes its settings when it is told to
      r.low_speed_update = 0;
      if (r.rst) T.zero = f;
      if (!taken || !r.clock_divider) continue;
      const bool apb = g == 0 ? r.tick_sel : r.tick_sel && LEDC.conf.slow_clk_sel;
      T.other = !apb;
      const int64_t tick = r.pause ? 0 : r.clock_divider * (int64_t)(HZ / 80e6), all = 1LL << r.duty_resolution;
      if (tick != T.tick || all != T.all) {
        const int64_t count = T.tick ? (f - T.zero) / T.tick % all : 0;
        T.tick = tick; T.all = all; T.zero = f - count * tick;
      }
    }
    for (int c = 0; c < 8; c++) {
      auto& r = LEDC.channel_group[g].channel[c];
      PwmChannel& C = g_channel[g][c];
      if (r.conf1.duty_start) {
        r.conf1.duty_start = 0;  // the hardware clears it
        if (r.conf1.duty_scale) unsupported("LEDC fade");
        C.asked = true;
      }
      if (C.asked && (g == 0 || r.conf0.low_speed_update)) { C.asked = false; C.start = true; }
      r.conf0.low_speed_update = 0;
    }
  }
}
static void pwmStart() {}
