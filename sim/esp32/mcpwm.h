// The motor control PWM peripherals of the simulated ESP32: part of mcu.cpp, which includes it once. From the registers alone, as the
// technical reference manual describes them (chapter "Motor Control PWM"):
//
//   timers       count up and down between 0 and the period; interrupts at 0 and at the period
//   operators    two comparators, whose new values are taken at 0, at the period or at once; two generators, whose level is
//                set at each of these events; levels forced by the program
//   dead time    delay of the rising edge on one path, of the falling edge on the other, with their inversions
// Not simulated: counting up only or down only, synchronisation, captures, faults, carrier. Using one is an event mcu_unsupported.
#include "soc/mcpwm_struct.h"
#include "soc/mcpwm_periph.h"
#ifdef SIM_ESP32C6  // one unit; the same registers with other names, and the divider of its clock outside
#include "soc/pcr_struct.h"
extern "C" { mcpwm_dev_t MCPWM0; pcr_dev_t PCR; }
static mcpwm_dev_t* const g_units[] = {&MCPWM0};
static int64_t unitTick(int) { return PCR.pwm_clk_conf.pwm_div_num + 1; }
#define gen cmpr  // the value of a comparator
#define carrier_en chopper_en
#define dt_red db_red
#define dt_fed db_fed
#define dt_red_upmethod db_red_upmethod
#define dt_fed_upmethod db_fed_upmethod
#define dt_deb_mode db_deb_mode
#define dt_a_outswap db_a_outswap
#define dt_b_outswap db_b_outswap
#define dt_red_insel db_red_insel
#define dt_fed_insel db_fed_insel
#define dt_red_outinvert db_red_outinvert
#define dt_fed_outinvert db_fed_outinvert
#define dt_a_outbypass db_a_outbypass
#define dt_b_outbypass db_b_outbypass
#define dt_clk_sel db_clk_sel
#else
extern "C" { mcpwm_dev_t MCPWM0, MCPWM1; }
static mcpwm_dev_t* const g_units[] = {&MCPWM0, &MCPWM1};
static int64_t unitTick(int u) { return g_units[u]->clk_cfg.clk_prescale + 1; }
#endif
static const int UNITS = SOC_MCPWM_GROUPS;
struct PwmTimer {
  bool on = false;
  int64_t zero = 0;     // the last time it was at 0 [ticks of HZ]
  int64_t done = -1;    // the events up to this count from 0 are done (0 to 2 x peak)
  uint32_t peak = 0;    // period in use
};
struct PwmOperator {
  uint32_t cmp[2] = {0, 0}, act[2] = {0, 0};  // in use; the registers may hold the next ones
  bool gen[2] = {false, false}, out[2] = {false, false};  // level set by the events, level after the forcing
  int64_t rise = -1000000, fall = -1000000;  // the last edges of the inputs of the two delays
};
struct PwmUnit { PwmTimer t[3]; PwmOperator o[3]; };
static PwmUnit g_unit[UNITS];

static int64_t tick(int u, int t) { return unitTick(u) * (g_units[u]->timer[t].timer_cfg0.timer_prescale + 1); }
static int timerOf(int u, int o) { return g_units[u]->operator_timersel.val >> 2 * o & 3; }
static int64_t deadTick(int u, int o) { return g_units[u]->operators[o].dt_cfg.dt_clk_sel ? tick(u, timerOf(u, o)) : unitTick(u); }
static void raise(int u, int bit) { g_units[u]->int_raw.val |= 1u << bit; g_units[u]->int_st.val = g_units[u]->int_raw.val & g_units[u]->int_ena.val; }
// the levels after the forcing, and the edges that they make at the inputs of the delays
static void outputs(int u, int o, int64_t h) {
  auto& r = g_units[u]->operators[o];
  PwmOperator& O = g_unit[u].o[o];
  const bool before[2] = {O.out[0], O.out[1]};
  const uint32_t mode[2] = {r.gen_force.gen_a_cntuforce_mode, r.gen_force.gen_b_cntuforce_mode};
  for (int g = 0; g < 2; g++) O.out[g] = mode[g] == 1 ? false : mode[g] == 2 ? true : O.gen[g];
  const int red = r.dt_cfg.dt_red_insel, fed = r.dt_cfg.dt_fed_insel;
  if (O.out[red] && !before[red]) O.rise = h;
  if (!O.out[fed] && before[fed]) O.fall = h;
}
static void action(int u, int o, int shift, int64_t h) {
  PwmOperator& O = g_unit[u].o[o];
  for (int g = 0; g < 2; g++) {
    const int a = O.act[g] >> shift & 3;
    if (a) O.gen[g] = a == 1 ? false : a == 2 ? true : !O.gen[g];
  }
  outputs(u, o, h);
}
// new values of the comparators and of the actions: when = 1 at zero, 2 at the period, 0: those that wait for nothing
static void load(int u, int o, int when) {
  auto& r = g_units[u]->operators[o];
  PwmOperator& O = g_unit[u].o[o];
  for (int c = 0; c < 2; c++) {
    const int m = r.gen_stmp_cfg.val >> 4 * c & 15;
    if (when ? m & when && !(m & 8) : !m) O.cmp[c] = r.timestamp[c].gen;
  }
  const int m = r.gen_cfg0.gen_cfg_upmethod;
  if (when ? m & when && !(m & 8) : !m) for (int g = 0; g < 2; g++) O.act[g] = r.generator[g].val;
}
static void timerEvent(int u, int t, int64_t at, int64_t h) {  // at: count from the last zero, 0 to 2 x peak - 1
  auto& r = g_units[u]->timer[t];
  PwmTimer& T = g_unit[u].t[t];
  const bool zero = at == 0, full = at == T.peak;
  if (zero) {
    if (r.timer_cfg0.timer_period_upmethod == 1 || r.timer_cfg0.timer_period_upmethod == 0) T.peak = r.timer_cfg0.timer_period;
    raise(u, 3 + t);
  }
  if (full) raise(u, 6 + t);
  const int start = r.timer_cfg1.timer_start;
  if ((zero && (start == 0 || start == 3)) || (full && (start == 1 || start == 4))) { T.on = false; raise(u, t); }
  for (int o = 0; o < 3; o++) {
    if (timerOf(u, o) != t) continue;
    if (zero) { load(u, o, 1); action(u, o, 0, h); }
    if (full) { load(u, o, 2); action(u, o, 14, h); }
    for (int c = 0; c < 2; c++) {  // counting up: 0 to peak - 1, down: peak to 1
      const uint32_t x = g_unit[u].o[o].cmp[c];
      const bool up = x < T.peak && at == x, down = x >= 1 && x <= T.peak && at == 2 * (int64_t)T.peak - x;
      if (up) action(u, o, 4 + 2 * c, h);
      if (down) action(u, o, 16 + 2 * c, h);
      if (up || down) raise(u, 15 + o + 3 * c);
    }
  }
  g_changes++;
}
// the count from 0 of the next event of a timer after the ones done, 2 x peak: back to 0
static int64_t nextCount(int u, int t) {
  const PwmTimer& T = g_unit[u].t[t];
  const int64_t all = 2 * (int64_t)T.peak;
  int64_t n = T.done < T.peak ? T.peak : all;
  for (int o = 0; o < 3; o++) {
    if (timerOf(u, o) != t) continue;
    for (int64_t x : g_unit[u].o[o].cmp) {
      if (x < T.peak && x > T.done) n = std::min(n, x);
      if (x >= 1 && x <= T.peak && all - x > T.done) n = std::min(n, all - x);
    }
  }
  return n;
}
static int64_t pwmNext() {
  int64_t n = INT64_MAX;
  for (int u = 0; u < UNITS; u++) for (int t = 0; t < 3; t++) if (g_unit[u].t[t].on) n = std::min(n, g_unit[u].t[t].zero + nextCount(u, t) * tick(u, t));
  return n;
}
static void pwmRun(int64_t now) {
  for (;;) {
    const int64_t n = pwmNext();
    if (n > now) return;
    for (int u = 0; u < UNITS; u++)
      for (int t = 0; t < 3; t++) {
        PwmTimer& T = g_unit[u].t[t];
        if (!T.on) continue;
        int64_t at = nextCount(u, t);
        if (T.zero + at * tick(u, t) != n) continue;
        if (at == 2 * (int64_t)T.peak) { T.zero = n; at = 0; }
        T.done = at;
        timerEvent(u, t, at, n);
      }
  }
}
static void delays(int u, int o, int64_t& red, int64_t& fed) {
  red = (g_units[u]->operators[o].dt_red_cfg.dt_red + 1) * deadTick(u, o);
  fed = (g_units[u]->operators[o].dt_fed_cfg.dt_fed + 1) * deadTick(u, o);
}
static bool operatorLevel(int u, int o, int g, int64_t h) {
  const auto& c = g_units[u]->operators[o].dt_cfg;
  const PwmOperator& O = g_unit[u].o[o];
  int64_t red, fed;
  delays(u, o, red, fed);
  const bool r = (O.out[c.dt_red_insel] && h >= O.rise + red) != (bool)c.dt_red_outinvert;
  const bool f = (O.out[c.dt_fed_insel] || h < O.fall + fed) != (bool)c.dt_fed_outinvert;
  const bool path[2] = {c.dt_a_outbypass ? O.out[0] : r, c.dt_b_outbypass ? O.out[1] : f};
  return path[(g ? c.dt_b_outswap : c.dt_a_outswap) ? 1 - g : g];
}
static bool findSignal(int signal, int& u, int& o, int& g) {
  for (u = 0; u < UNITS; u++) for (o = 0; o < 3; o++) for (g = 0; g < 2; g++)
    if ((int)mcpwm_periph_signals.groups[u].operators[o].generators[g].pwm_sig == signal) return true;
  return false;
}
static bool pwmLevel(int signal, int64_t h) {
  int u, o, g;
  return findSignal(signal, u, o, g) && operatorLevel(u, o, g, h);
}
static double pwmDuty(int signal) {  // part of the period asked for by the comparator that this output uses
  int u, o, g;
  if (!findSignal(signal, u, o, g)) return 0;
  const PwmOperator& O = g_unit[u].o[o];
  const uint32_t peak = g_unit[u].t[timerOf(u, o)].peak;
  return peak ? std::min(1.0, (double)O.cmp[O.act[g] >> 6 & 3 ? 1 : 0] / peak) : 0;
}
static bool pwmForcedLow(int signal) {  // this output is always low, by the forcing or by the value of its comparator
  int u, o, g;
  if (!findSignal(signal, u, o, g)) return true;
  const auto& r = g_units[u]->operators[o];
  const uint32_t mode = g ? r.gen_force.gen_b_cntuforce_mode : r.gen_force.gen_a_cntuforce_mode;
  const bool bypass = g ? r.dt_cfg.dt_b_outbypass : r.dt_cfg.dt_a_outbypass, inverted = !bypass && (g ? r.dt_cfg.dt_fed_outinvert : r.dt_cfg.dt_red_outinvert);
  if (mode) return (mode == 2) == inverted;
  if (!bypass) return false;
  const PwmOperator& O = g_unit[u].o[o];
  const uint32_t peak = g_unit[u].t[timerOf(u, o)].peak;
  bool rises = O.gen[g] || (O.act[g] & 3) >= 2 || (O.act[g] >> 14 & 3) >= 2;
  for (int k = 0; k < 2; k++) rises |= (O.cmp[k] < peak && (O.act[g] >> (4 + 2 * k) & 3) >= 2) || (O.cmp[k] >= 1 && O.cmp[k] <= peak && (O.act[g] >> (16 + 2 * k) & 3) >= 2);
  return !rises;
}
static int64_t pwmNextEdge(int64_t h) {  // events of the timers, ends of the delays
  int64_t n = pwmNext();
  for (int u = 0; u < UNITS; u++) for (int o = 0; o < 3; o++) {
    int64_t red, fed;
    delays(u, o, red, fed);
    for (int64_t x : {g_unit[u].o[o].rise + red, g_unit[u].o[o].fall + fed}) if (x > h) n = std::min(n, x);
  }
  return n;
}
static void pwmStatus(int u, int64_t h) {  // what the program reads
  for (int t = 0; t < 3; t++) {
    const PwmTimer& T = g_unit[u].t[t];
    if (!T.on) continue;
    const int64_t x = (h - T.zero) / tick(u, t);
    const bool down = x >= T.peak;
    uint32_t v = down ? 2 * T.peak - x : x;
#if defined(SIM_ESP32S3) || defined(SIM_ESP32C6)
    v = down ? v - 1 : v + 1 > T.peak ? 0 : v + 1;  // these chips give the count to come: mcpwm_ll_timer_get_count_value() puts it right
#endif
    g_units[u]->timer[t].timer_status.timer_value = v;
    g_units[u]->timer[t].timer_status.timer_direction = down;
  }
}
static uint32_t g_ncif[UNITS][3];
static void pwmBefore() { for (int u = 0; u < UNITS; u++) pwmStatus(u, toH(simTime())); }
static void pwmAfter() {
  const int64_t h = toH(simTime());
  for (int u = 0; u < UNITS; u++) {
    mcpwm_dev_t& r = *g_units[u];
    if (r.int_clr.val) { r.int_raw.val &= ~r.int_clr.val; r.int_clr.val = 0; }
    r.int_st.val = r.int_raw.val & r.int_ena.val;
    for (int t = 0; t < 3; t++) {
      PwmTimer& T = g_unit[u].t[t];
      const auto& c = r.timer[t];
      if (!T.on || !c.timer_cfg0.timer_period_upmethod) if (T.peak != c.timer_cfg0.timer_period) { if (T.on) unsupported("period of a running timer changed at once"); T.peak = c.timer_cfg0.timer_period; }
      const bool go = c.timer_cfg1.timer_start >= 2 && c.timer_cfg1.timer_mod;
      if (go && !T.on) {
        if (c.timer_cfg1.timer_mod != 3) { unsupported("MCPWM timer that does not count up and down"); continue; }
        T.on = true; T.zero = h; T.done = 0;
        timerEvent(u, t, 0, h);
      }
      if (T.on && !c.timer_cfg1.timer_mod) T.on = false;
      if (c.timer_sync.timer_synci_en) unsupported("synchronisation of a MCPWM timer");
    }
    for (int o = 0; o < 3; o++) {
      auto& p = r.operators[o];
      load(u, o, 0);
      if (p.dt_cfg.dt_deb_mode) unsupported("MCPWM dead time on both edges of one path");
      if (p.dt_cfg.dt_fed_upmethod || p.dt_cfg.dt_red_upmethod) unsupported("MCPWM dead time changed later than at once");
      if (p.carrier_cfg.carrier_en) unsupported("MCPWM carrier");
      if (p.fh_cfg0.val) unsupported("MCPWM fault");
      const uint32_t nci = p.gen_force.gen_a_nciforce | p.gen_force.gen_b_nciforce << 1;
      if (nci != g_ncif[u][o]) unsupported("MCPWM level forced until the next event");
      g_ncif[u][o] = nci;
      if (p.gen_force.gen_cntuforce_upmethod) unsupported("MCPWM level forced later than at once");
      outputs(u, o, h);
    }
  }
}
static void pwmStart() {
  for (mcpwm_dev_t* r : g_units) for (auto& o : r->operators) { o.dt_cfg.dt_a_outbypass = o.dt_cfg.dt_b_outbypass = 1; }
}
