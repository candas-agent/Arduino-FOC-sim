#include "stepper.h"
#include <cmath>
#include <algorithm>

StepperPlant::StepperPlant(const StepperParams& p) : P(p) {
  Ts = 1.0 / P.fpwm;
  // at rest, without current, the rotor sits on the nearest detent (4 theta_e = 0 mod 2 pi)
  double the = P.th0;
  if (P.det > 0) the = std::round(the / (M_PI / 2)) * (M_PI / 2);
  th = the / P.pp;
  th_start = th;
}

double StepperPlant::id() const { const double e = elAngle(); return i[0] * std::cos(e) + i[1] * std::sin(e); }
double StepperPlant::iq() const { const double e = elAngle(); return -i[0] * std::sin(e) + i[1] * std::cos(e); }

void StepperPlant::advance(double dt) {
  const double target = t + dt;
  if (ext) {
    pause = false;
    while (target - t > 1e-12 && !pause) step(std::min(Ts / P.hdiv, target - t));
    return;
  }
  while (target - t > 1e-12) {
    if (t >= per_end - 1e-12) {  // PWM update event: new duties and enables
      t = std::max(t, per_end);
      per_end = t + Ts;
      for (int x = 0; x < 2; x++) u[x] = std::min(1.0, std::max(-1.0, pend[x]));
      en = pend_en;
    }
    step(std::min({Ts / P.hdiv, per_end - t, target - t}));
  }
}

// kinetic and magnetic energy, and the one of the detent torque
inline double StepperPlant::stored() const {
  detentTrig(elAngle());
  return P.J * w * w / 2 + P.L * (i[0] * i[0] + i[1] * i[1]) / 2 - P.det * cs_det / (4 * P.pp);
}

// Three phase driver off: voltages v of the two coils, leg voltage A - C and B - C. A leg with a current conducts through
// the body diode of its low side (current to the motor) or of its high side. A leg without current floats, unless its
// voltage would leave the rails by more than a diode. e: R i + back-EMF of each coil.
void StepperPlant::sharedLegOff(const double* e, double* v) const {
  const double lo = -P.vf, hi = P.vbus + P.vf, out[3] = {i[0], i[1], -(i[0] + i[1])};
  double n[3] = {0, 0, 0};
  bool on[3];
  int free = 0;
  for (int k = 0; k < 3; k++) {
    on[k] = std::fabs(out[k]) > 1e-9;
    if (on[k]) n[k] = out[k] > 0 ? lo : hi; else free++;
  }
  if (free == 3) {  // no current: only the back-EMF between two legs can start one, through the two outer diodes
    const double em[3] = {e[0], e[1], 0};
    const int a = (int)(std::max_element(em, em + 3) - em), b = (int)(std::min_element(em, em + 3) - em);
    if (em[a] - em[b] <= hi - lo) { v[0] = e[0]; v[1] = e[1]; return; }
    n[a] = hi; n[b] = lo;
    on[a] = on[b] = true;
  }
  // at most one leg floats here: the voltage that keeps its current at zero
  if (!on[2]) n[2] = (n[0] + n[1] - e[0] - e[1]) / 2;
  for (int x = 0; x < 2; x++) if (!on[x]) n[x] = n[2] + e[x];
  for (double& x : n) x = std::min(hi, std::max(lo, x));
  v[0] = n[0] - n[2]; v[1] = n[1] - n[2];
}

// Dead time, averaged over the PWM period: at one edge the leg carries its mean current less the ripple, at the other the mean
// plus the ripple, and each edge loses half of td x fpwm x vbus against the current it finds. Between -+5 mA: in proportion.
double StepperPlant::legLoss(double amps, double ripple) const {
  auto side = [](double x) { return std::min(1.0, std::max(-1.0, x / .005)); };
  return P.td * P.fpwm * P.vbus / 2 * (side(amps - ripple) + side(amps + ripple));
}

// Taken from the voltages v of the coils. H-bridge: one of its two legs switches, the other stays low. Three phase driver: the
// three legs switch, and leg C carries both currents back.
void StepperPlant::deadTime(double* v) const {
  double ripple[2], lost[2];
  for (int x = 0; x < 2; x++) {  // half of the peak to peak, centred PWM: the coil sees one pulse per period, two on a three phase driver
    ripple[x] = P.vbus * std::fabs(u[x]) * (1 - std::fabs(u[x])) / ((P.hybrid ? 4 : 2) * P.L * P.fpwm);
    lost[x] = !P.hybrid && u[x] == 0 ? 0 : legLoss(i[x], ripple[x]);
  }
  const double back = P.hybrid ? legLoss(-i[0] - i[1], std::max(ripple[0], ripple[1])) : 0;
  for (int x = 0; x < 2; x++) v[x] = u[x] * P.vbus - lost[x] + back;
}

void StepperPlant::step(double h) {
  if (!energy.begun) energy.store(stored());
  const double i0[2] = {i[0], i[1]}, w0 = w;
  const double e = elAngle(), em = e + P.pp * w * h / 2;  // back-EMF of the middle of the step
  const double emf[2] = {-P.kt * w * std::sin(em), P.kt * w * std::cos(em)}, sn = std::sin(e), cs = std::cos(e);
  const double k = P.R * h / (2 * P.L);
  auto next = [&](int x, double v) { return ((1 - k) * i[x] + h / P.L * (v - emf[x])) / (1 + k); };  // mean current in R
  double vs[2], vd[2] = {u[0] * P.vbus, u[1] * P.vbus};  // shared leg C, driver off; bridges on
  if (P.td > 0 && !ext) deadTime(vd);
  const bool shared = P.hybrid && en == 0;
  if (shared) {
    const double es[2] = {P.R * i[0] + emf[0], P.R * i[1] + emf[1]};
    sharedLegOff(es, vs);
    i[0] = next(0, vs[0]); i[1] = next(1, vs[1]);
    // a diode stops the current of its leg at zero
    const bool za = i0[0] * i[0] < 0, zb = i0[1] * i[1] < 0, zc = (i0[0] + i0[1]) * (i[0] + i[1]) < 0;
    if (za + zb + zc > 1) i[0] = i[1] = 0;
    else if (zc) { i[0] = (i[0] - i[1]) / 2; i[1] = -i[0]; }
    else { if (za) i[0] = 0; if (zb) i[1] = 0; }
    for (double& x : i) if (std::fabs(x) < 1e-9) x = 0;
  }
  for (int x = 0; x < 2 && !shared; x++) {
    if (en >> x & 1) { i[x] = next(x, vd[x]); continue; }
    // bridge off: the current flows back to the bus through the body diodes until zero. It starts again when the back-EMF
    // is higher than the bus and two diodes
    const double vc = P.vbus + 2 * P.vf;
    if (i[x] != 0) {
      const double ni = next(x, i[x] > 0 ? -vc : vc);
      i[x] = ni * i[x] <= 0 ? 0 : ni;
    } else if (std::fabs(emf[x]) > vc) i[x] = next(x, emf[x] > 0 ? vc : -vc);
  }
  for (double& x : i) if (std::fabs(x) < 1e-140) x = 0;  // as in plant.cpp: numbers too small are slow
  detentTrig(e);
  te = P.kt * (-i[0] * sn + i[1] * cs);
  const double tl = t >= P.tload ? P.tl : 0, fr = P.tc + tl;
  const double net = te - P.B * w - P.det * sn_det;
  double dw;
  if (std::fabs(w) < 1e-4) {  // at rest: the dry friction holds the rotor up to its value
    if (std::fabs(net) <= fr) { dw = 0; w = 0; } else dw = (net - fr * (net > 0 ? 1 : -1)) / P.J;
  } else {
    dw = (net - fr * (w > 0 ? 1 : -1)) / P.J;
    if ((w + dw * h) * w < 0) { w = 0; dw = 0; }
  }
  w += dw * h;  // semi-implicit: the angle moves with the new speed (stable for the stiff detent / holding torque)
  th += w * h;
  t += h;
  const double wm = (w0 + w) / 2, vc = P.vbus + 2 * P.vf;
  double p = fr * std::fabs(wm) + P.B * wm * wm;
  for (int x = 0; x < 2; x++) {
    const double m = (i0[x] + i[x]) / 2;
    p += P.R * m * m;
    energy.in += (shared ? vs[x] * m : (en >> x & 1) ? vd[x] * m : -vc * std::fabs(m)) * h;  // with the two diodes
  }
  energy.out += p * h;
  energy.store(stored());
  if (P.ppr > 0) updateEnc();
}

void StepperPlant::updateEnc() {
  const long c = (long)std::floor((th - th_start) * 4 * P.ppr / (2 * M_PI));
  while (enc_count != c) {
    enc_count += c > enc_count ? 1 : -1;
    const int a0 = encA();
    enc_q = (int)(((enc_count % 4) + 4) % 4);
    if (onEnc) onEnc(encA() != a0 ? 0 : 1);
  }
}
