#include "plant.h"
#include <cmath>
#include <algorithm>

static const double S3 = 1.7320508075688772;

Plant::Plant(const PlantParams& p) : heat(p.heat), P(p) {
  Ts = 1.0 / P.fpwm;
  tdf = (P.td + P.tsw) / Ts;
  th = P.locked ? 0 : P.th0;
  vb = vc = P.vbus;
  // the dry friction holds the rotor at th0, unless the cogging is stronger there: then it sits in the nearest detent of
  // the first line (ncog*mech + cogph = pi)
  if (P.cog > 0 && !P.locked && std::fabs(cogging(th)) > std::max(P.tc, P.ts)) {
    double k = std::round((P.ncog * th / P.pp + P.cogph - M_PI) / (2 * M_PI));
    th = (M_PI - P.cogph + 2 * M_PI * k) * P.pp / P.ncog;
  }
  th_start = th;  // the encoder counts from the power-up position
  seed = P.seed ? P.seed : 1;
  updateHall();
}

// torque of the three cogging lines at the electrical angle x
double Plant::cogging(double x) const {
  double c = 0;
  if (P.cog != 0) c += P.cog * std::sin(P.ncog * x / P.pp + P.cogph);
  if (P.cog2 != 0) c += P.cog2 * std::sin(P.ncog2 * x / P.pp + P.cogph2);
  if (P.cog3 != 0) c += P.cog3 * std::sin(P.ncog3 * x / P.pp + P.cogph3);
  return c;
}

void Plant::cogTrig() const {
  if (th == th_cog) return;
  th_cog = th;
  const double c[3] = {P.cog, P.cog2, P.cog3}, n[3] = {P.ncog, P.ncog2, P.ncog3}, ph[3] = {P.cogph, P.cogph2, P.cogph3};
  for (int k = 0; k < 3; k++) if (c[k] != 0) { const double x = n[k] * th / P.pp + ph[k]; sn_cog[k] = std::sin(x); cs_cog[k] = std::cos(x); }
}

double Plant::gauss() {
  auto rnd = [&]() { seed = (uint32_t)((uint64_t)seed * 16807 % 2147483647); return seed / 2147483647.0; };
  double u1 = rnd() + 1e-12, u2 = rnd();
  return std::sqrt(-2 * std::log(u1)) * std::cos(2 * M_PI * u2);
}

void Plant::setDuty(double a, double b, double c) { Dp[0] = a; Dp[1] = b; Dp[2] = c; }

// sine and cosine of the rotor angle, computed once per angle
void Plant::trig() const {
  if (th != th_trig) { th_trig = th; cs_th = std::cos(th); sn_th = std::sin(th); }
}

inline void Plant::phaseCurrents_(double& a, double& b, double& c) const {
  trig();
  const double cs = cs_th, sn = sn_th;
  a = id * cs - iq * sn;
  b = -a / 2 + S3 / 2 * (id * sn + iq * cs);
  c = -a - b;
}
void Plant::phaseCurrents(double& a, double& b, double& c) const { phaseCurrents_(a, b, c); }

// Hall signals as square waves on the true electrical angle. Edges placed so that the library with the bench
// settings (HallSensor + SmoothingSensor, zero_electric_angle 2.09 = 2pi/3, Direction::CCW) sees the sector centres
// at the true angle: A high on [30, 210) deg, B on [270, 90), C on [150, 330), i.e. forward (theta rising)
// 2-6-4-5-1-3. Each bit switches with an optional hysteresis (a bit only changes once the angle is hhyst/2 past
// its nominal edge, in the direction of travel). hea/heb/hec move the rising edge of A/B/C, hda/hdb/hdc the falling
// one (duty error). hjit: each edge moves by a random offset (sd hjit); after crossing a rising edge the falling edge
// gets a new offset and vice versa (the edge just crossed keeps its own, so a new draw cannot switch the bit back).
void Plant::updateHall() {
  auto m = [](double x) { x = std::fmod(x, 360.0); return x < 0 ? x + 360 : x; };
  const double d = th * 180 / M_PI, hy = P.hhyst / 2;
  if (std::fabs(d - hall_at) < hall_slack) return;
  const double ph[3] = {30 + P.hoff + P.hea + hjr[0], 270 + P.hoff + P.heb + hjr[1], 150 + P.hoff + P.hec + hjr[2]};
  const double hd[3] = {P.hda, P.hdb, P.hdc};
  int code = 0;
  double slack = 360;  // distance to the nearest edge
  for (int k = 0; k < 3; k++) {
    int bit = 4 >> k, old = hall < 0 ? -1 : (hall & bit) ? 1 : 0;
    double x = m(d - ph[k]), fall = 180 + hd[k] + hjf[k] - hjr[k];
    int on = x < fall;
    slack = on == old ? std::min({slack, x, std::fabs(x - fall), 360 - x}) : -1;
    if (old >= 0 && on != old && hy > 0) {  // inside the hysteresis band of an edge: keep the old level
      double dist = std::min(std::fabs(x), std::min(std::fabs(x - fall), std::fabs(x - 360)));
      if (dist < hy) on = old;
    }
    code |= on ? bit : 0;
  }
  if (hall < 0) { hall = code; return; }
  int ch = code ^ hall;
  hall = code;
  // margin: rounding errors of the angle, which grow with the number of turns
  hall_at = d; hall_slack = ch ? -1 : slack - 1e-6 - 1e-12 * std::fabs(d);
  if (ch) edges.push_back({t, code});
  for (int k = 0; k < 3; k++) if (ch & (4 >> k)) {
    if (P.hjit > 0) {  // only drawn when used: same random sequence without jitter
      bool rising = ((code & (4 >> k)) != 0) == (w >= 0);  // the edge just crossed (backward: on at the falling edge)
      if (rising) hjf[k] = P.hjit * gauss(); else hjr[k] = P.hjit * gauss();
    }
    hall_edges++; if (onHall) onHall(k);
  }
}

// electrical state equations at one instant, without the voltages of the terminals: did/dt = did + vd / Ld ...
inline Plant::Elec Plant::elec(double id_, double iq_, double idl_, double iql_, double idl2_, double iql2_, double th_, double we) const {
  Elec e;
  if (th_ == th) { trig(); e.cs = cs_th; e.sn = sn_th; }
  else { e.cs = std::cos(th_); e.sn = std::sin(th_); }
  const double psi = psi_now;
  const double Ld = P.Ld, Lq = P.Lq;
  // back-EMF per unit of we*psi in d/q (fundamental: 0, 1); harmonics 5, 7 in the phases
  double gd = 0, gq = 1;
  if (P.h5 != 0 || P.h7 != 0) {
    double g[3];
    for (int x = 0; x < 3; x++) { const double a = th_ - x * 2 * M_PI / 3; g[x] = -(std::sin(a) + P.h5 * std::sin(5 * a) + P.h7 * std::sin(7 * a)); }
    const double ga = (2 * g[0] - g[1] - g[2]) / 3, gb = (g[1] - g[2]) / S3;
    gd = ga * e.cs + gb * e.sn; gq = -ga * e.sn + gb * e.cs;
  }
  e.emd = we * psi * gd; e.emq = we * psi * gq;
  if (eddy()) {
    // series: R, the direct part (1 - e) L, and the part e L in parallel with R_e = 2 pi fe e L (current idl / iql in
    // e L); flux psi_d = (1 - ed) Ld id + ed Ld idl, same on q
    const double we_ = 2 * M_PI * P.fe, wq_ = 2 * M_PI * (P.feq > 0 ? P.feq : P.fe), eLd = P.ed * Ld, eLq = P.eq * Lq;
    e.Ld = Ld - eLd; e.Lq = Lq - eLq;
    // second part, the same with its own corner (apart, so that nothing at all changes without it)
    const bool two = eddy2();
    const double w2d = 2 * M_PI * P.fe2, w2q = 2 * M_PI * (P.feq2 > 0 ? P.feq2 : P.fe2), eLd2 = P.ed2 * Ld, eLq2 = P.eq2 * Lq;
    if (two) { e.Ld -= eLd2; e.Lq -= eLq2; }
    const double f = saturate(e, id_, iq_);
    double fd = f * e.Ld * id_ + eLd * idl_, fq = f * e.Lq * iq_ + eLq * iql_;
    if (two) { fd += eLd2 * idl2_; fq += eLq2 * iql2_; }
    e.did = (-P.R * id_ - we_ * eLd * (id_ - idl_) + we * fq - e.emd) / e.Ld;
    e.diq = (-P.R * iq_ - wq_ * eLq * (iq_ - iql_) - we * fd - e.emq) / e.Lq;
    e.didl = we_ * (id_ - idl_); e.diql = wq_ * (iq_ - iql_);
    if (two) {
      e.didl2 = w2d * (id_ - idl2_); e.diql2 = w2q * (iq_ - iql2_);
      e.did -= eLd2 * e.didl2 / e.Ld; e.diq -= eLq2 * e.diql2 / e.Lq;
    }
    e.te = 1.5 * P.pp * (psi * (gd * id_ + gq * iq_) + fd * iq_ - fq * id_);
  } else if (P.lsat > 0) {
    e.Ld = Ld; e.Lq = Lq;
    const double f = saturate(e, id_, iq_), fd = f * Ld * id_, fq = f * Lq * iq_;
    e.did = (-P.R * id_ + we * fq - e.emd) / e.Ld;
    e.diq = (-P.R * iq_ - we * fd - e.emq) / e.Lq;
    e.te = 1.5 * P.pp * (psi * (gd * id_ + gq * iq_) + fd * iq_ - fq * id_);
  } else {
    e.Ld = Ld; e.Lq = Lq;
    e.did = (-P.R * id_ + we * Lq * iq_ - e.emd) / Ld;
    e.diq = (-P.R * iq_ - we * Ld * id_ - e.emq) / Lq;
    e.te = 1.5 * P.pp * (psi * (gd * id_ + gq * iq_) + (Ld - Lq) * id_ * iq_);
  }
  if (P.lsat > 0) {  // the slopes of both axes depend on both currents: voltages over the linear inductances -> di/dt
    const double ud = e.did * e.Ld, uq = e.diq * e.Lq;
    e.did = e.gdd * ud + e.gdq * uq; e.diq = e.gdq * ud + e.gqq * uq;
  }
  e.rd = -we * iq_; e.rq = we * id_;
  return e;
}

// Magnetic saturation. Flux of an axis = f L i, f = a + (1 - a) / sqrt(1 + s): it always grows with the current, the part a
// (air) in proportion. s holds both currents weighted by their inductance, so that both fluxes come from one magnetic
// energy. Returns f; in e: the inverse of the slopes d(flux) / d(current), smaller than f L.
double Plant::saturate(Elec& e, double id_, double iq_) const {
  if (P.lsat <= 0) return 1;
  const double a = satAir(), k = satK(e.Ld, e.Lq), g = 1 / std::sqrt(1 + k * (e.Ld * id_ * id_ + e.Lq * iq_ * iq_));
  const double f = a + (1 - a) * g, c = (1 - a) * k * g * g * g;
  const double md = e.Ld * f - c * e.Ld * e.Ld * id_ * id_, mq = e.Lq * f - c * e.Lq * e.Lq * iq_ * iq_;
  const double mx = -c * e.Ld * e.Lq * id_ * iq_, det = md * mq - mx * mx;
  e.gdd = mq / det; e.gqq = md / det; e.gdq = -mx / det;
  return f;
}

// Voltage v[x] of the nodes without current (nofl[x]) whose MOSFETs are both off: the one that keeps their current at
// zero, unless it leaves the rails by more than a diode drop. Then this diode conducts (nofl[x] cleared): the back-EMF is
// rectified into the bus. clamp false: the diodes keep the state they have.
void Plant::freeNodes(const Elec& e, double* v, bool* nofl, bool clamp) const {
  const double lo = -P.vf, hi = vb + P.vf;
  // unit vector of each phase in d/q: i_x = id c - iq s
  const double c[3] = {e.cs, -e.cs / 2 + S3 / 2 * e.sn, -e.cs / 2 - S3 / 2 * e.sn};
  const double s[3] = {e.sn, -e.sn / 2 - S3 / 2 * e.cs, -e.sn / 2 + S3 / 2 * e.cs};
  auto m = [&](int x, int k) {  // d(di_x/dt) / dv_k
    if (P.lsat > 0) return 2.0 / 3 * (e.gdd * c[x] * c[k] - e.gdq * (c[x] * s[k] + s[x] * c[k]) + e.gqq * s[x] * s[k]);
    return 2.0 / 3 * (c[x] * c[k] / e.Ld + s[x] * s[k] / e.Lq);
  };
  // the rotation of the axes turns id, iq too
  auto r = [&](int x) { return c[x] * (e.did + e.rd) - s[x] * (e.diq + e.rq); };
  for (int pass = 0; pass < 4; pass++) {
    int f[3], n = 0, o = -1;
    for (int x = 0; x < 3; x++) if (nofl[x]) f[n++] = x; else o = x;
    if (n == 0) return;
    if (n == 3) {  // no current at all: the back-EMF of each phase around a common voltage
      double em[3];
      for (int x = 0; x < 3; x++) em[x] = e.emd * c[x] - e.emq * s[x];
      const int a = (int)(std::max_element(em, em + 3) - em), b = (int)(std::min_element(em, em + 3) - em);
      if (clamp && em[a] - em[b] > hi - lo) { v[a] = hi; v[b] = lo; nofl[a] = nofl[b] = false; continue; }
      for (int x = 0; x < 3; x++) v[x] = em[x] + (lo + hi - em[a] - em[b]) / 2;
      return;
    }
    if (n == 1) {
      const int x = f[0], a = (x + 1) % 3, b = (x + 2) % 3;
      v[x] = -(r(x) + m(x, a) * v[a] + m(x, b) * v[b]) / m(x, x);
    } else {
      const int x = f[0], y = f[1];
      const double bx = -r(x) - m(x, o) * v[o], by = -r(y) - m(y, o) * v[o], det = m(x, x) * m(y, y) - m(x, y) * m(y, x);
      v[x] = (bx * m(y, y) - by * m(x, y)) / det; v[y] = (by * m(x, x) - bx * m(y, x)) / det;
    }
    if (!clamp) return;
    int worst = -1;
    double most = 0;
    for (int k = 0; k < n; k++) {
      const double out = std::max(v[f[k]] - hi, lo - v[f[k]]);
      if (out > most) { most = out; worst = f[k]; }
    }
    if (worst < 0) return;
    v[worst] = v[worst] > hi ? hi : lo;
    nofl[worst] = false;
  }
}

// the current of the phases of the mask is exactly zero
void Plant::zeroCurrents(const bool* z) {
  const int n = z[0] + z[1] + z[2];
  if (!n) return;
  if (n > 1) { id = iq = 0; return; }
  double i[3];
  phaseCurrents(i[0], i[1], i[2]);
  const int x = z[0] ? 0 : z[1] ? 1 : 2, a = (x + 1) % 3, b = (x + 2) % 3;
  const double half = (i[a] - i[b]) / 2;
  i[x] = 0; i[a] = half; i[b] = -half;
  trig();
  const double al = i[0], be = (i[1] - i[2]) / S3, cs = cs_th, sn = sn_th;
  id = al * cs + be * sn; iq = -al * sn + be * cs;
}

// incremental encoder: one count per quarter line from the power-up position, one edge (A or B) per count
void Plant::updateEnc() {
  const long c = (long)std::floor((th - th_start) / P.pp * 4 * P.ppr / (2 * M_PI));
  while (enc_count != c) {
    enc_count += c > enc_count ? 1 : -1;
    const int a0 = encA();
    enc_q = (int)(((enc_count % 4) + 4) % 4);
    if (onEnc) onEnc(encA() != a0 ? 0 : 1);
  }
}

void Plant::gates(int x, double& high, double& low, double& dead) const {
  high = en_hi >> x & 1 ? std::min(1.0, std::max(0.0, g_hh[x])) : 0;
  low = en_lo >> x & 1 ? 1 - std::min(1.0, std::max(0.0, g_ll[x])) : 0;
  dead = high > 0 && low > 0 ? (g_ll[x] - g_hh[x]) * Ts / 2 : 0;
}

// start of a PWM period: update event (new duties), ADC sample (old model: at the top, here), switching segments
void Plant::newPeriod() {
  if (vsum_t > 0) { for (int x = 0; x < 3; x++) { vper[x] = vsum[x] / vsum_t; vsum[x] = 0; } vsum_t = 0; }
  if (scope_on) { scope_on = false; scope_ready = true; }
  double a, b, c;
  const bool win = adcWindow();
  if (!win) {
    phaseCurrents(a, b, c);
    if (P.tset > 0) {  // the sample is taken (1 - D - tdf) Ts / 2 after the low side turned on (previous duties)
      double* ph[3] = {&a, &b, &c};
      for (int x = 0; x < 3; x++) {
        const double ton = (1 - D[x] - tdf) * Ts / 2 - P.tasym;  // duty 0: low side on all along, settled
        *ph[x] *= D[x] <= 0 ? 1 : ton > 0 ? 1 - std::exp(-ton / P.tset) : 0;
      }
    }
  }
  for (int x = 0; x < 3; x++) { d_prev[x] = D[x]; D[x] = std::min(1.0, std::max(0.0, Dp[x])); }
  en = pend_en; en_hi = pend_hi; en_lo = pend_lo;
  if (!win) {
    ev_n = 0;
    nconv++;
    adc_a = (1 + P.gaina) * a + P.offa + P.noise * gauss();
    adc_b = (1 + P.gainb) * b + P.offb + P.noise * gauss();
    if (P.adc3) adc_c = c + P.noise * gauss();  // only drawn when used: same random sequence for 2 phases
  } else {  // conversions at the end of their windows, during this period (advance() stops there)
    const double sp = std::min(1.0, std::max(0.0, P.adc_sp));
    ev_n = P.adc3 ? 3 : 2; ev_i = 0;
    for (int k = 0; k < ev_n; k++) ev_t[k] = per_end + (1 - sp) * Ts / 2 + k * P.adc_tconv + P.adc_tsamp;
  }
  double t0 = per_end;
  per_end = t0 + Ts;
  double pts[32] = {0, Ts};
  int np = 2;
  double hh[3], ll[3];
  const double dt[3] = {P.dta, P.dtb, P.dtc}, ds[3] = {P.dsa, P.dsb, P.dsc};
  for (int x = 0; x < 3; x++) {
    // high side on when carrier < hh, low side on when carrier > ll (carrier 0..1 over half a period: hh is the
    // high side time per period over Ts); per leg: dead time + dt[x] at each edge, edges shifted by ds[x]
    hh[x] = D[x] - tdf - (dt[x] + ds[x]) / Ts; ll[x] = D[x] + tdf + (dt[x] - ds[x]) / Ts;
    // duty exactly 0 or 1: the compare never matches, no edge, so no dead time either: one side on all period
    // (dead time made by two compare values: the edges remain)
    if (split_compare) {} else if (D[x] <= 0) { hh[x] = -1; ll[x] = -1; } else if (D[x] >= 1) { hh[x] = 2; ll[x] = 2; }
    g_hh[x] = hh[x]; g_ll[x] = ll[x];
    for (double v : {hh[x], ll[x]}) if (v > 0 && v < 1) { pts[np++] = (1 - v) * Ts / 2; pts[np++] = (1 + v) * Ts / 2; }
    if (P.tasym != 0) for (double v : {(1 - hh[x]) * Ts / 2 - P.tasym, (1 + ll[x]) * Ts / 2 + P.tasym, low_ok[x] - t0}) if (v > 0 && v < Ts) pts[np++] = v;
    qres[x] = P.qboot > 0 && D[x] > 0 && D[x] < 1 ? P.qboot * D[x] / (1 - D[x]) : 0;
  }
  std::sort(pts, pts + np);
  segs.clear(); si = 0;
  for (int i = 0; i + 1 < np; i++) {
    double s0 = pts[i], s1 = pts[i + 1];
    if (s1 - s0 < 1e-12) continue;
    double tm = (s0 + s1) / 2, cm = tm < Ts / 2 ? 1 - 2 * tm / Ts : 2 * tm / Ts - 1;
    Seg g{t0 + s0, t0 + s1, {0, 0, 0}};
    for (int x = 0; x < 3; x++) g.st[x] = cm < hh[x] && (en_hi >> x & 1) ? 1 : cm > ll[x] && (en_lo >> x & 1) ? 0 : 2;
    if (P.tasym != 0) for (int x = 0; x < 3; x++) {
      const bool high = tm > (1 - hh[x]) * Ts / 2 - P.tasym && tm < (1 + hh[x]) * Ts / 2;
      const bool low = (tm < (1 - ll[x]) * Ts / 2 && t0 + tm > low_ok[x]) || tm > (1 + ll[x]) * Ts / 2 + P.tasym;
      g.st[x] = high && (en_hi >> x & 1) ? 1 : low && (en_lo >> x & 1) ? 0 : 2;
    }
    segs.push_back(g);
  }
  for (int x = 0; x < 3; x++) low_ok[x] = ll[x] > 0 && ll[x] < 2 ? t0 + (1 + ll[x]) * Ts / 2 + P.tasym : 0;
  if (scope_req) {
    scope_req = false; scope_on = true; scope_ready = false; scope.clear();
    for (int x = 0; x < 3; x++) scope_D[x] = D[x];
    scope_Ts = Ts; scope_tdf = tdf; scope_vb = vb; scope_en = en;
    if (!win) { scope_nadc = 1; scope_adc[0] = 0; }  // one sample of all phases at the period start
    else { scope_nadc = ev_n; for (int k = 0; k < ev_n; k++) scope_adc[k] = ev_t[k] - t0; }
  }
}
void Plant::scopePush(const double* ii, const int* st) {
  ScopePt q;
  q.t = (float)(t - (per_end - Ts));
  for (int x = 0; x < 3; x++) { q.v[x] = (float)vn[x]; q.i[x] = (float)ii[x]; q.st[x] = (int8_t)st[x]; }
  scope.push_back(q);
}

// One step: midpoint rule for the currents (with the slope of the start of the step only, the current of a fast motor is a
// few % wrong and the bus receives energy that does not exist).
void Plant::sub(double h, const int* st) {
  double ii[3], vv[3], rs[3] = {0, 0, 0};
  if (!energy.begun) energy.store(stored());
  phaseCurrents_(ii[0], ii[1], ii[2]);
  if (scope_on && scope.empty()) scopePush(ii, st);
  if (P.cbus <= 0) vb = P.vbus;
  else if (P.esr > 0) {  // the current of the capacitor jumps at each edge, and the bus voltage with it
    double ib = 0;
    for (int x = 0; x < 3; x++) if (st[x] == 1 || (st[x] == 2 && ii[x] < 0)) ib += ii[x];
    vb = busNode(0, ib);
  }
  const double V = vb, Cn = P.coss;
  double ibus = 0;           // inverter input current
  for (int x = 0; x < 3; x++) t_diode[x] = 0; e_coss = 0;
  double on[3] = {0, 0, 0};  // part of the step that each phase is tied to the + rail (high side on or upper diode)
  // Both MOSFETs off and no capacitance to charge (dead time without coss, or driver off, where it is charged at once):
  // the current goes through a diode until it reaches zero, then the node is free
  bool diode[3] = {false, false, false}, nofl[3] = {false, false, false};
  for (int x = 0; x < 3; x++) {
    // the current first empties the bootstrap diode (qboot), the node stays at 0 for that part of the step
    double hold = 0;
    if (st[x] == 2 && qres[x] > 0 && ii[x] < 0 && (en >> x & 1) && per_end - t > Ts / 2) {
      hold = std::min(h, -qres[x] / ii[x]); qres[x] += ii[x] * hold;
      if (hold >= h) { vv[x] = vn[x] = 0; continue; }
    }
    const double hr = h - hold;  // time left for the node to rise
    if (st[x] == 1) {  // hard turn-on: the bus charges the node capacitance to V (half of that energy is lost)
      if (Cn > 0 && vn[x] < V) ibus += Cn * (V - vn[x]) / h;
      if (Cn > 0) e_coss += vn[x] < V ? Cn * (V - vn[x]) * (V - vn[x]) / 2 : Cn * (vn[x] * vn[x] - V * V) / 2;
      vv[x] = V; rs[x] = P.rds; vn[x] = V; on[x] = 1;
    }
    else if (st[x] == 0) { if (Cn > 0) e_coss += Cn * vn[x] * vn[x] / 2; vv[x] = 0; rs[x] = P.rds; vn[x] = 0; }
    else if (Cn <= 0 && hold > 0) { t_diode[x] = 1; vn[x] = V + P.vf; vv[x] = vn[x] * hr / h; on[x] = hr / h; }
    else if (Cn <= 0 || !(en >> x & 1)) {
      diode[x] = true; t_diode[x] = 1;
      if (std::fabs(ii[x]) < 1e-9) { nofl[x] = true; vv[x] = 0; }
      else vv[x] = ii[x] > 0 ? -P.vf : V + P.vf;
    }
    else {  // both off: the current charges the node capacitance until a body diode clamps it
      double v0 = vn[x], sl = -ii[x] / Cn;
      if (sl == 0) vv[x] = v0;
      else {
        double vc = sl < 0 ? -P.vf : V + P.vf, tr = (vc - v0) / sl;  // clamp voltage
        if (tr <= 0) { vv[x] = vn[x] = vc; t_diode[x] = 1; if (sl > 0) on[x] = 1; }
        else if (tr >= hr) { vv[x] = v0 + sl * hr / 2; vn[x] = v0 + sl * hr; }
        else { vv[x] = ((v0 + vc) / 2 * tr + vc * (hr - tr)) / hr; vn[x] = vc; t_diode[x] = (hr - tr) / h; if (sl > 0) on[x] = (hr - tr) / h; }
        if (hold > 0) vv[x] *= hr / h;
      }
    }
  }
  const double we = w * P.pp;
  auto dq = [&](const Elec& e, const double* i, double& did, double& diq) {
    double u[3];
    for (int x = 0; x < 3; x++) u[x] = vv[x] - i[x] * rs[x];
    const double al = (2 * u[0] - u[1] - u[2]) / 3, be = (u[1] - u[2]) / S3;
    const double ud = al * e.cs + be * e.sn, uq = -al * e.sn + be * e.cs;
    if (P.lsat > 0) { did = e.did + e.gdd * ud + e.gdq * uq; diq = e.diq + e.gdq * ud + e.gqq * uq; }
    else { did = e.did + ud / e.Ld; diq = e.diq + uq / e.Lq; }
  };
  const bool any = diode[0] || diode[1] || diode[2];
  double did, diq;
  const Elec e1 = elec(id, iq, idl, iql, idl2, iql2, th, we);
  if (any) freeNodes(e1, vv, nofl, true);
  dq(e1, ii, did, diq);
  const double idm = id + did * h / 2, iqm = iq + diq * h / 2;
  const Elec e2 = elec(idm, iqm, idl + e1.didl * h / 2, iql + e1.diql * h / 2, idl2 + e1.didl2 * h / 2, iql2 + e1.diql2 * h / 2, th + we * h / 2, we);
  if (any) freeNodes(e2, vv, nofl, false);
  const double al = idm * e2.cs - iqm * e2.sn, be = idm * e2.sn + iqm * e2.cs;
  const double im[3] = {al, -al / 2 + S3 / 2 * be, -al / 2 - S3 / 2 * be};
  dq(e2, im, did, diq);
  const double didl = e2.didl, diql = e2.diql;
  te = e2.te;
  for (int x = 0; x < 3; x++) vsum[x] += (vv[x] - im[x] * rs[x]) * h;
  vsum_t += h;
  for (int x = 0; x < 3; x++) if (diode[x]) { vn[x] = vv[x]; if (!nofl[x] && vv[x] > V) on[x] = 1; }
  double dw = 0, fr = 0;
  const bool cogs = P.cog != 0 || P.cog2 != 0 || P.cog3 != 0;
  const double w0 = w;
  if (!P.locked) {
    double tl = t >= P.tload ? P.tl : 0, cog = 0;
    if (cogs) { cogTrig(); if (P.cog != 0) cog += P.cog * sn_cog[0]; if (P.cog2 != 0) cog += P.cog2 * sn_cog[1]; if (P.cog3 != 0) cog += P.cog3 * sn_cog[2]; }
    fr = P.tc + (P.brake ? tl : 0);
    const double net = te - (P.brake ? 0 : tl) - P.B * w + cog;
    if (P.ts > P.tc) { const double x = P.vs > 0 ? w / P.vs : 1e9; fr += (P.ts - P.tc) * std::exp(-x * x); }
    if (std::fabs(w) < 1e-4) { if (std::fabs(net) <= fr) { dw = 0; w = 0; } else dw = (net - fr * (net > 0 ? 1 : -1)) / P.J; }
    else { dw = (net - fr * (w > 0 ? 1 : -1)) / P.J; if ((w + dw * h) * w < 0) { w = 0; dw = 0; } }
  }
  if (P.heat.on) heat.step(h, ii, st, V, P.rds, P.vf, P.heat);
  iq_acc += iq * h; i2_acc += (id * id + iq * iq) * h;
  if (P.ed > 0 || P.eq > 0)  // heat of the eddy currents
    energy.out += 1.5 * 2 * M_PI * h * (P.fe * P.ed * P.Ld * square(id - idl + (did - didl) * h / 2) +
                                        (P.feq > 0 ? P.feq : P.fe) * P.eq * P.Lq * square(iq - iql + (diq - diql) * h / 2));
  if (eddy2()) {
    const double didl2 = e2.didl2, diql2 = e2.diql2;
    energy.out += 1.5 * 2 * M_PI * h * (P.fe2 * P.ed2 * P.Ld * square(id - idl2 + (did - didl2) * h / 2) +  // heat of the second part
                                        (P.feq2 > 0 ? P.feq2 : P.fe2) * P.eq2 * P.Lq * square(iq - iql2 + (diq - diql2) * h / 2));
    idl2 += didl2 * h; iql2 += diql2 * h;
  }
  id += did * h; iq += diq * h; idl += didl * h; iql += diql * h;
  // currents that fade away never reach zero, and the processor computes several times slower with the numbers too small for
  // a normal double that they become: 0 below 1e-140 A (its square is still a normal double)
  for (double* i : {&id, &iq, &idl, &iql, &idl2, &iql2}) if (std::fabs(*i) < 1e-140) *i = 0;
  th += (we + dw * h / 2 * P.pp) * h; w += dw * h; t += h;
  double nw[3];
  phaseCurrents_(nw[0], nw[1], nw[2]);
  if (any) {  // a diode stops the current when it reaches zero
    bool z[3];
    for (int x = 0; x < 3; x++) z[x] = nofl[x] || (diode[x] && std::fabs(ii[x]) >= 1e-9 && ii[x] * nw[x] <= 0);
    zeroCurrents(z);
    phaseCurrents_(nw[0], nw[1], nw[2]);
  }
  for (int x = 0; x < 3; x++) ibus += on[x] * (ii[x] + nw[x]) / 2;
  busStep(h, ibus);
  account(h, ii, nw, st, w0, V, fr);
  energy.store(stored());
  if (scope_on) scopePush(ii, st);
  updateHall();
  if (P.ppr > 0) updateEnc();
  if (P.rec_dt > 0) while (t >= rec_next) {
    double a, b, c; phaseCurrents_(a, b, c);
    rec.push_back({(float)t, (float)a, (float)b, (float)c, (float)id, (float)iq, (float)w, (float)th, (float)te});
    rec_next += P.rec_dt;
  }
}

// bus capacitor: C dvc/dt = ic, vb = vc + esr ic, ic = isup - ibus, isup = (vbus - vb) / rsup (implicit: rsup * cbus can be
// shorter than h), the brake resistor takes vb / rbrake while its switch is closed; isup is clamped to [-isink, isrc]; the
// protection board of a battery (or its plug pulled out) closes one way or both; above vbr the MOSFETs take the current.
// Bus voltage after h seconds of ibus (h = 0: now), the supply current is left in isup.
double Plant::busNode(double h, double ibus) {
  const double rs = std::max(P.rsup, 1e-4), k = h / P.cbus + P.esr, gb = braking ? 1 / P.rbrake : 0;
  const double hi = P.supply_open || !bms.canDischarge() ? 0 : P.isrc > 0 ? P.isrc : INFINITY;
  const double lo = P.supply_open || !bms.canCharge() ? 0 : -P.isink;
  auto supply = [&](double v) { return std::min(hi, std::max(lo, (P.vbus - v) / rs)); };
  double v = (vc + k * (P.vbus / rs - ibus)) / (1 + k / rs + k * gb);
  isup = (P.vbus - v) / rs;
  if (isup > hi || isup < lo) {
    isup = isup > hi ? hi : lo;
    v = (vc + k * (isup - ibus)) / (1 + k * gb);
  }
  if (P.esr > 0 && P.vbr > 0 && v > P.vbr) { v = P.vbr; isup = supply(v); }
  return std::max(0.0, v);
}

inline void Plant::busStep(double h, double ibus) {
  if (P.cbus <= 0) { isup = ibus; vb = P.vbus; }
  else {
    if (P.rbrake > 0) braking = vb > (braking ? P.vbrake - P.vbrake_hyst : P.vbrake);
    vb = busNode(h, ibus);
    const double ib = braking ? vb / P.rbrake : 0;
    e_brake += vb * ib * h;
    if (P.esr > 0) {
      const double ic = (vb - vc) / (h / P.cbus + P.esr);
      if (P.vbr > 0 && vb >= P.vbr) e_av += vb * std::max(0.0, isup - ibus - ib - ic) * h;
      vc += ic * h / P.cbus;
      energy.out += P.esr * ic * ic * h;
    } else {
      if (P.vbr > 0 && vb > P.vbr) { e_av += P.cbus * (vb * vb - P.vbr * P.vbr) / 2; vb = P.vbr; }
      vc = vb;
    }
    if (!P.supply_open) bms.step(h, t, isup, vb, P.bms);
  }
  isup_acc += isup * h;
}

// kinetic, magnetic and capacitor energy; the cogging torque comes from the angle, so it is stored too
inline double Plant::stored() const {
  double Ld = (1 - P.ed) * P.Ld, Lq = (1 - P.eq) * P.Lq;
  if (eddy2()) { Ld -= P.ed2 * P.Ld; Lq -= P.eq2 * P.Lq; }
  const double li2 = Ld * id * id + Lq * iq * iq;
  double e = P.J * w * w / 2 + 0.75 * (P.ed * P.Ld * idl * idl + P.eq * P.Lq * iql * iql);
  if (eddy2()) e += 0.75 * (P.ed2 * P.Ld * idl2 * idl2 + P.eq2 * P.Lq * iql2 * iql2);
  if (P.lsat > 0) {  // flux x current less the integral of the flux over the current
    const double a = satAir(), k = satK(Ld, Lq), g = std::sqrt(1 + k * li2);
    e += 1.5 * ((1 - a) * (li2 / g - (g - 1) / k) + a * li2 / 2);
  } else e += 0.75 * li2;
  if (P.cbus > 0) e += P.cbus * vc * vc / 2;
  if (P.coss > 0) for (int x = 0; x < 3; x++) e += P.coss * vn[x] * vn[x] / 2;
  if (P.cog != 0 || P.cog2 != 0 || P.cog3 != 0) {
    cogTrig();
    if (P.cog != 0) e += P.cog / P.ncog * cs_cog[0];
    if (P.cog2 != 0) e += P.cog2 / P.ncog2 * cs_cog[1];
    if (P.cog3 != 0) e += P.cog3 / P.ncog3 * cs_cog[2];
  }
  return e;
}

// account of one step: currents and speed before and after it, state of the legs, dry friction with the brake
inline void Plant::account(double h, const double* i0, const double* i1, const int* st, double w0, double v0, double fr) {
  double p = 0;
  for (int x = 0; x < 3; x++) {
    const double i = (i0[x] + i1[x]) / 2;
    p += P.R * i * i + (st[x] == 2 ? t_diode[x] * P.vf * std::fabs(i) : P.rds * i * i);
  }
  const double wm = (w0 + w) / 2;
  if (!P.locked) p += fr * std::fabs(wm) + P.B * wm * wm + (P.brake || t < P.tload ? 0 : P.tl * wm);
  energy.in += isup * (v0 + vb) / 2 * h;
  energy.out += p * h + e_coss;
}

void Plant::advance(double dt) {
  const double target = t + dt, hmax = Ts / P.hdiv;
  // the caller can have changed the parameters or the state since the last call
  psi_now = psi(); hall_slack = -1; th_cog = NAN;
  if (ext) {
    const bool dead = en && (st_ext[0] == 2 || st_ext[1] == 2 || st_ext[2] == 2);
    pause = false;
    while (target - t > 1e-12 && !pause) sub(std::min(dead ? std::min(hmax, 0.2e-6) : hmax, target - t), st_ext);
    return;
  }
  while (target - t > 1e-12) {
    if (t >= per_end - 1e-12) { t = per_end; newPeriod(); }
    while (si < segs.size() && segs[si].b <= t + 1e-12) si++;
    if (si >= segs.size()) { t = per_end; continue; }
    const Seg& g = segs[si];
    bool dead = g.st[0] == 2 || g.st[1] == 2 || g.st[2] == 2;
    double hm = dead ? std::min(hmax, (g.b - g.a) / 6) : hmax;
    double h = std::min({hm, g.b - t, target - t});
    if (ev_i < ev_n) h = std::min(h, std::max(0.0, ev_t[ev_i] - t));
    if (h <= 1e-13 && ev_i < ev_n && ev_t[ev_i] - t <= 1e-12) { adcSample(ev_i++); continue; }
    if (h <= 0) { t = g.b; continue; }
    sub(h, g.st);
    while (ev_i < ev_n && ev_t[ev_i] - t <= 1e-12) adcSample(ev_i++);
  }
}

// shunt under the low side of phase k, now: output of its amplifier for the phase current i (see adc_shunt)
double Plant::shuntReading(int k, double i) const {
  if (!(en_lo >> k & 1)) return P.adc_off;
  const double t0 = per_end - Ts, dead = tdf * Ts;  // edges: as in adcSample
  auto settled = [&](double dt) { return dt <= 0 ? 0 : P.tset > 0 ? 1 - std::exp(-dt / P.tset) : 1; };
  const double on = d_prev[k] <= 0 ? -1e30 : t0 - (1 - d_prev[k]) * Ts / 2 + dead + P.tasym;
  // out of the leg: the body diode of the low side keeps the current in the shunt until the high side turns on
  const double off = D[k] <= 0 ? 1e30 : t0 + (1 - D[k]) * Ts / 2 + (i > 0 ? dead - P.tasym : 0);
  return P.adc_off + (i - P.adc_off) * settled(std::min(t, off) - on) * (1 - settled(t - off));
}

// conversion k (phase a, b, c) ends now: value held by the sample-and-hold over [now - tsamp, now]
void Plant::adcSample(int k) {
  nconv++;
  double ii[3];
  phaseCurrents_(ii[0], ii[1], ii[2]);
  const double now = t, t0 = per_end - Ts;
  double v;
  if (P.adc_shunt) v = (1 + (k == 0 ? P.gaina : k == 1 ? P.gainb : 0)) * shuntReading(k, ii[k]) + (k == 0 ? P.offa : k == 1 ? P.offb : 0);
  else if (!(en >> k & 1)) v = 0;  // phase off (driver disabled): no current (simfw adds the low side off shift)
  else {
    // edges as the timer makes them (the switching segments centre the dead time on the duty edge, right for the
    // volt-seconds only): the low side gate turns off at the compare (duty) edge, the high side one dead time later;
    // the low side turned on one dead time after the compare edge of the previous period
    const double dead = tdf * Ts;
    // duty 0: the low side stays on (no compare edge); previous duty 0: it was already on
    const double off0 = D[k] <= 0 ? 1e30 : t0 + (1 - D[k]) * Ts / 2, hon = off0 + dead - P.tasym;
    const double lon = d_prev[k] <= 0 ? -1e30 : t0 - (1 - d_prev[k]) * Ts / 2 + dead + P.tasym;
    const double ws = now - P.adc_tsamp;
    // valid input: the phase current with the settling and the switching transient since the low side turn-on
    const double ton = std::max(0.0, std::min(now, off0) - lon);
    const double gain = k == 0 ? 1 + P.gaina : k == 1 ? 1 + P.gainb : 1, ofs = k == 0 ? P.offa : k == 1 ? P.offb : 0;
    double vv = ii[k] * gain * (P.tset > 0 ? 1 - std::exp(-ton / P.tset) : 1) + ofs;
    if (P.adc_ring != 0) vv += P.adc_ring * std::exp(-ton / P.adc_ring_t);
    // node after the low side turn-off: body diode of the low side while i > 0 in the dead time (node below ground,
    // reads +rail), else the high side or its diode (node at the bus, reads -rail)
    const bool lowon = D[k] < 1;
    const double d_off = !lowon ? P.adc_tsamp : std::max(0.0, std::min(now - off0, now - ws));
    const double d_on = std::max(0.0, P.adc_tsamp - d_off);
    const double rail = (ii[k] > 0 && now < hon) ? P.adc_rail : -P.adc_rail;
    const bool full_off = !lowon || (P.adc_tsamp <= 0 && now >= off0);
    if (P.adc_tau > 0) {
      double x = adc_hold;
      x = vv + (x - vv) * std::exp(-d_on / P.adc_tau);
      if (d_off > 0) x = rail + (x - rail) * std::exp(-d_off / P.adc_tau);
      v = x;
    } else v = (d_off > 0 || full_off) ? rail : vv;
  }
  adc_hold = v;
  v += P.noise * gauss();
  if (k == 0) adc_a = v; else if (k == 1) adc_b = v; else adc_c = v;
  adc_i[k] = ii[k];
  if (k < ev_n - 1) return;
  const double read[3] = {adc_a, adc_b, adc_c};
  for (int x = 0; x < ev_n; x++) { adc_last[x] = read[x]; adc_true[x] = adc_i[x]; }
}
