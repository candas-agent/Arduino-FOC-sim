// Model of a two phase (bipolar) stepper motor driven by two H-bridges. Units: SI.
//
// Coils A and B are 90 electrical degrees apart; the rotor flux is aligned with coil A at electrical angle 0
// (theta_e = pp x mechanical angle). Per coil: v = R i + L di/dt + e, with the back-EMF
//   e_a = -kt w sin(theta_e),  e_b = kt w cos(theta_e)
// and the torque kt (-i_a sin(theta_e) + i_b cos(theta_e)) = kt iq (kt [N m/A] = back-EMF constant [V s/rad]),
// plus the detent torque -det sin(4 theta_e) (one period per full step: the rotor rests on a full step when no
// current flows).
//
// Perfect board by default (td: dead time): each H-bridge applies its signed duty x bus voltage, averaged over the PWM period (no ripple, no
// dead time; the off-time of the duty recirculates through the low sides, slow decay). A coil whose bridge is
// disabled (both sides of both legs off) only conducts through the body diodes: its current decays to zero against
// the bus and stays there, unless the back-EMF is higher than the bus and two diodes: it then flows back to the bus.
// With a three phase driver (hybrid) the coils share leg C: with the driver off the diodes of the three legs decide together.
#pragma once
#include <cmath>
#include <cstdint>
#include "power.h"

struct StepperParams {
  double vbus = 12;          // supply voltage (ideal bus)
  double fpwm = 25000;       // PWM frequency: new duties are applied at the next period
  double vf = 0.8;           // body diode drop (disabled bridge)
  int pp = 50;               // pole pairs (200 full steps per turn: 4 full steps per electrical period)
  double R = 1.5, L = 2.8e-3;  // coil resistance and inductance
  double kt = 0.17;          // torque constant [N m/A] = back-EMF constant [V s/rad]
  double det = 0.01;         // detent torque amplitude [N m]
  double J = 1e-5, B = 1e-5, tc = 0.002;  // inertia, viscous and dry friction
  double tl = 0, tload = 0;  // load torque [N m] from time tload [s], opposing the motion
  double th0 = 0;            // initial electrical angle [rad] (the rotor then settles on the nearest detent)
  double ppr = 0;            // incremental encoder lines per turn (0: none)
  double hdiv = 16;          // integration steps per PWM period
  double td = 0;             // dead time [s]: each leg that switches loses td x fpwm x vbus against its current (not with setBridges())
  bool hybrid = false;       // three phase driver: coil A between legs A and C, coil B between legs B and C (ua = duty A - C...)
};

class StepperPlant {
 public:
  explicit StepperPlant(const StepperParams& p);
  void setCoils(double ua, double ub) { pend[0] = ua; pend[1] = ub; }  // signed duties -1..1, next PWM period
  void setCoilEnable(int mask) { pend_en = mask & 3; }  // bit 0: bridge of coil A switching, bit 1: coil B
  bool enabled() const { return en != 0; }
  double duty(int x) const { return x > 1 ? 0 : ext ? d_ext[x] : u[x]; }  // signed duty applied in the current period
  // the bridges are switched from outside (the outputs of a simulated timer) from now on, no PWM period of the model's own.
  // v: voltage of each coil now, as a part of the bus (-1, 0 or 1); duties: for the trace only; mask: bridges enabled
  void setBridges(const int* v, const double* duties, int mask) {
    ext = true; en = mask;
    for (int x = 0; x < 2; x++) { u[x] = v[x]; d_ext[x] = duties[x]; }
  }
  bool pause = false;  // set by onEnc with setBridges(): advance() stops there, the caller first deals with the edge
  void configure(double fpwm) { P.fpwm = fpwm; Ts = 1.0 / fpwm; }
  void advance(double dt);
  double time() const { return t; }
  double mechAngle() const { return th; }
  double elAngle() const { return th * P.pp; }
  void coilCurrents(double& a, double& b) const { a = i[0]; b = i[1]; }
  // currents in the rotor frame (d: along the rotor flux, q: torque)
  double id() const;
  double iq() const;
  // incremental encoder (A/B quadrature, 4 x ppr counts per turn, counted from the power-up position)
  int encA() const { return enc_q >= 2; }
  int encB() const { return enc_q == 1 || enc_q == 2; }
  long enc_count = 0;
  void (*onEnc)(int which) = nullptr;  // called at each encoder edge, which = 0 (A), 1 (B)
  double w = 0, te = 0;  // mechanical speed [rad/s], motor torque [N m]
  StepperParams P;
  Energy energy;  // the supply is ideal: the energy of the coils, over each PWM period

 private:
  void step(double h);
  void sharedLegOff(const double* e, double* v) const;
  double stored() const;
  double legLoss(double amps, double ripple) const;
  void deadTime(double* v) const;
  // sine and cosine of 4 theta_e (detent torque and its energy), computed once per angle
  void detentTrig(double e) const { if (e != e_det) { e_det = e; sn_det = std::sin(4 * e); cs_det = std::cos(4 * e); } }
  mutable double e_det = NAN, sn_det = 0, cs_det = 1;
  void updateEnc();
  double t = 0, Ts, per_end = 0;
  double th = 0, th_start = 0;
  bool ext = false;
  double d_ext[2] = {0, 0};
  double i[2] = {0, 0}, u[2] = {0, 0}, pend[2] = {0, 0};
  int en = 0, pend_en = 0, enc_q = 0;
};
