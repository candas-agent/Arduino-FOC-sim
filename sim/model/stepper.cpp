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
double StepperPlant::stored() const {
  return P.J * w * w / 2 + P.L * (i[0] * i[0] + i[1] * i[1]) / 2 - P.det * std::cos(4 * elAngle()) / (4 * P.pp);
}

void StepperPlant::step(double h) {
  if (!energy.begun) energy.store(stored());
  const double i0[2] = {i[0], i[1]}, w0 = w;
  const double e = elAngle(), em = e + P.pp * w * h / 2;  // back-EMF of the middle of the step
  const double emf[2] = {-P.kt * w * std::sin(em), P.kt * w * std::cos(em)}, sn = std::sin(e), cs = std::cos(e);
  const double k = P.R * h / (2 * P.L);
  auto next = [&](int x, double v) { return ((1 - k) * i[x] + h / P.L * (v - emf[x])) / (1 + k); };  // mean current in R
  for (int x = 0; x < 2; x++) {
    if (en >> x & 1) { i[x] = next(x, u[x] * P.vbus); continue; }
    // bridge off: the current flows back to the bus through the body diodes until zero. It starts again when the back-EMF
    // is higher than the bus and two diodes
    const double vc = P.vbus + 2 * P.vf;
    if (i[x] != 0) {
      const double ni = next(x, i[x] > 0 ? -vc : vc);
      i[x] = ni * i[x] <= 0 ? 0 : ni;
    } else if (std::fabs(emf[x]) > vc) i[x] = next(x, emf[x] > 0 ? vc : -vc);
  }
  te = P.kt * (-i[0] * sn + i[1] * cs);
  const double tl = t >= P.tload ? P.tl : 0, fr = P.tc + tl;
  const double net = te - P.B * w - P.det * std::sin(4 * e);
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
    energy.in += ((en >> x & 1) ? u[x] * P.vbus * m : -vc * std::fabs(m)) * h;  // with the two diodes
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
