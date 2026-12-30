// Model of a 6PWM power stage + hoverboard motor. Defaults: GD32F130 split board, calibrated on the bench log of
// 2026-11-18 (docs/test-log.md); other boards set their own values (benchfw: board profiles). Units: SI.
#pragma once
#include <vector>
#include <cmath>
#include <cstdint>
#include "power.h"

struct PlantParams {
  double vbus = 25.8;        // supply voltage (the firmware assumes SUPPLY_VOLTAGE 26)
  // bus: capacitor cbus fed by the supply through rsup; the supply sources up to isrc (0: no limit) and absorbs at
  // most isink (a lab supply absorbs ~nothing: braking energy charges the capacitor). cbus = 0: ideal bus at vbus
  double cbus = 0, rsup = 0.1, isink = 0, isrc = 0;
  double esr = 0;            // series resistance of that capacitor [Ohm] (electrolytic: tens of mOhm): most of the PWM ripple of the bus
  bool supply_open = false;  // battery unplugged (needs cbus > 0)
  double vbr = 0;            // breakdown voltage of the MOSFETs: they clamp the bus there (0: never), energy in e_av
  // brake resistor across the bus (needs cbus > 0): its switch closes above vbrake and opens vbrake_hyst below
  double rbrake = 0, vbrake = 0, vbrake_hyst = 1;  // rbrake 0: none
  BmsParams bms;             // protection board of a battery (needs cbus > 0)
  HeatParams heat;           // temperatures of the MOSFETs
  double fpwm = 16000;       // center-aligned PWM
  double td = 0.83e-6;       // dead time (DEAD_ZONE, 60 cycles)
  double tsw = 0.75e-6;      // turn-on minus turn-off delay, adds to the dead time (fitted)
  double vf = 0.8;           // body diode drop
  double rds = 0.005;        // MOSFET on resistance
  double coss = 5e-9;        // phase node capacitance, sets the commutation time during the dead time (fitted)
  // per leg (half-bridge) switching differences, legs A, B, C (gate drives of one board are not identical):
  // dta/dtb/dtc: extra dead time of the leg [s], adds to td + tsw at each edge (loss that follows the current sign);
  // dsa/dsb/dsc: shift of the leg's switching edges [s per PWM period], positive = the high side conducts that much
  // less and the low side that much more (a voltage offset of the leg that does not depend on the current).
  // 0: all legs alike. A leg whose dead time becomes negative conducts through both MOSFETs: not modelled, keep
  // td + tsw + dtx >= 0.
  double dta = 0, dtb = 0, dtc = 0, dsa = 0, dsb = 0, dsc = 0;
  // gate drives slower to turn one side on than the other (all legs, seen in the circuit simulation of the Gen 1
  // hoverboard board): the high side turns on tasym earlier and the low side tasym later, so the dead time is
  // td + tsw - tasym at the rising edge of the node and td + tsw + tasym at the falling one [s]. Keep td + tsw >= tasym.
  // The loss then has a part that does not follow the current sign (3rd harmonic of the current while turning).
  double tasym = 0;
  // bootstrap diode of the high side supply, slow to recover: a current that enters the leg first removes the charge
  // qboot D / (1 - D) [C] (D: duty) before the node can rise, during the dead time of the rising edge
  double qboot = 0;
  double R = 0.48;           // real phase resistance incl. wiring (fitted, calibration gives ~0.50)
  double Ld = 0.36858e-3, Lq = 0.36858e-3;
  // magnetic saturation: at the current isat [A] the flux of the windings (inductance x current) is lower by the fraction
  // lsat; it keeps growing above, slower and slower. The slope of the flux, which sets how fast the current changes, falls
  // more: about (1 - lsat)^3 at isat on the axis that has the current. lsat = 0: linear; below 1. With eddy currents, only the
  // part of the inductance without them saturates. Fully saturated iron still leaves the inductance of the air: far above
  // isat the slope falls to the fraction lair of the inductance, not to zero (assumed value; less when lsat is above 0.8).
  double lsat = 0, isat = 10, lair = 0.1;
  // eddy currents (laminations, magnets): the fraction ed (d axis) / eq (q axis) of the inductance sits in parallel
  // with a resistance R_e = 2 pi fe x that part, so the apparent inductance falls from Ld (low frequency, as an LCR
  // meter at 100 Hz) to (1 - ed) Ld well above fe [Hz], and the apparent resistance rises:
  // L(f) = L (1 - ed + ed / (1 + (f / fe)^2)). ed = eq = 0: no eddy currents (constant L)
  double ed = 0, eq = 0, fe = 3000, feq = 0;  // feq: corner of the q axis [Hz] (0: = fe)
  // second part of the same kind, in series with the first (both apart from the rest: ed + ed2 < 1, eq + eq2 < 1). One part
  // follows the inductance up to some kHz; the fast one gives the high resistance at 10 kHz and the peak of the current
  // after each PWM edge (falls back in some us). Hoverboard wheel, LCR meter at 0.1, 1 and 10 kHz: Ld 0.357 mH, ed 0.038 at
  // 628 Hz, ed2 0.468 at 17.3 kHz; Lq 0.557 mH, eq 0.234 at 101 Hz, eq2 0.354 at 13.9 kHz. ed2 = eq2 = 0: none
  double ed2 = 0, eq2 = 0, fe2 = 15000, feq2 = 0;  // feq2: corner of the q axis [Hz] (0: = fe2)
  // back-EMF harmonics 5 and 7 (fractions of the fundamental, phase back-EMF sin + h5 sin 5x + h7 sin 7x): a 6th
  // harmonic ripple of the d/q back-EMF and of the torque at constant current
  double h5 = 0, h7 = 0;
  double kv = 17;            // rpm/V (SimpleFOC convention, back-EMF ~0.324 V per rad/s)
  int pp = 15;
  double J = 0.01, B = 0.002, tc = 0.05;  // wheel inertia, viscous and dry friction (estimates)
  double ts = 0, vs = 0.05;  // static friction (breakaway torque, 0: = tc) and Stribeck velocity [rad/s]: the dry
                             // friction falls from ts at rest to tc in motion, tc + (ts - tc) exp(-(w / vs)^2)
  // cogging: torque cog * sin(ncog * mechanical angle + cogph) [Nm], zero mean, holds the rotor at rest up to its
  // amplitude (on top of the dry friction). ncog = LCM(slots, poles) per turn: 270 for 27 slots / 30 poles
  double cog = 0, ncog = 270, cogph = 0;
  // two more cogging lines, same form (cog2 * sin(ncog2 * mech + cogph2)...), 0 = none: a measured profile has several
  // (Phoque2 5065 motor: 14, 28 and 12 per turn). At the start the rotor is at th0 if the friction holds it there, else in the
  // nearest detent of the first line
  double cog2 = 0, ncog2 = 0, cogph2 = 0, cog3 = 0, ncog3 = 0, cogph3 = 0;
  double tl = 0, tload = 0;  // load torque [Nm] from time tload [s]
  bool brake = true;         // load opposes the motion (true) or constant torque (false)
  bool locked = false;       // rotor held (calibration, static vector)
  double th0 = 20.0 * 3.14159265358979 / 180;  // initial electrical angle
  // current sense errors left after the start-up offset calibration (R_ds_on sensing drifts with temperature and
  // switching): offset [A] and relative gain error of the two measured phases
  double offa = 0, offb = 0, gaina = 0, gainb = 0;  // (3rd phase, when measured: no error)
  double noise = 0.20;       // current sense noise sigma [A] (R_ds_on sensing, fitted: benchfw/noise_check.py)
  // current sense settling: the reading of a phase starts from 0 when its low side turns on and settles with this
  // time constant [s]; sampled in the middle of the low side window, so a short window (high duty) reads low
  // (0: ideal sense)
  double tset = 0;
  // ADC sampling instant and window (all 0 / sp 1: one ideal sample at the top of the carrier, the old model).
  // sp: trigger as the driver's sampling_point (fraction of the period, timer counting down: (1 - sp) Ts / 2 after
  // the top); conversion k (a, b, c) samples during [trigger + k tconv, + tsamp] and holds the value at its end.
  // Effective values (sampling time + delays of the gate and the amplifier), GD32 sweep of 2026-11-22: tsamp 1.25 us,
  // tconv 0.31 us (benchfw/sampling_sim.py); valid while the window ends before the compare (duty) edge, where the
  // low side gate turns off.
  // A window that reaches past the low side turn-off reads the node (dead time: diode, then high side on): the
  // amplifier rail, +-rail [A]. tau: sample-and-hold input time constant (0: follows the input; > 0: the cap starts
  // from the previous conversion of the ADC, i.e. cross-talk between channels with a short tsamp). ring [A], ring_t
  // [s]: additive error after the low side turn-on decaying exp(-t / ring_t) (switching transient, recovery of the
  // amplifier from its rail): an offset that depends on the duty, not seen by a calibration at 50 %.
  double adc_sp = 1, adc_tsamp = 0, adc_tconv = 0, adc_tau = 0, adc_rail = 80, adc_ring = 0, adc_ring_t = 1e-6;
  // adc_shunt: one shunt under each low side MOSFET (B-G431B-ESC1, most low-side boards), instead of the voltage of the
  // MOSFET itself (above). No current goes through it once the low side is off (nor its body diode, which takes the
  // current that flows out of the leg during the dead time): the amplifier goes back to adc_off [A] with the time constant
  // tset (0; another value for a board that measures on the MOSFET itself, whose node leaves 0 V); adc_tau and adc_ring are not used. Also samples at the top of the carrier with adc_tsamp = 0.
  bool adc_shunt = false;
  double adc_off = 0;
  bool adc3 = false;         // 3rd phase current measured too (adc_c)
  uint32_t seed = 12345;
  // hall sensors (GD32 bench alignment: zero_electric_angle 2.09, CCW, sequence 2-6-4-5-1-3 forward)
  double hoff = 0;           // common hall offset [electrical deg]
  double hea = 0, heb = 0, hec = 0;  // individual placement errors of A, B, C [electrical deg] (rising edge)
  double hda = 0, hdb = 0, hdc = 0;  // duty errors of A, B, C: high for 180 + hd [electrical deg] (falling edge)
  double hhyst = 0;          // hysteresis of each hall [electrical deg]
  double hjit = 0;           // edge jitter: each hall edge moves by a new random offset, sd hjit [electrical deg]
  double ppr = 0;            // incremental encoder lines per turn (A/B quadrature, 4 x ppr counts; 0: none)
  double rec_dt = 0;         // record the true state every rec_dt [s] (0: off)
  double hdiv = 48;          // integration step: at most one PWM period / hdiv (long runs: fewer, faster steps)
};

struct PlantSample { float t, ia, ib, ic, id, iq, w, th, te; };

class Plant {
 public:
  explicit Plant(const PlantParams& p);
  void setDuty(double a, double b, double c);  // applied at the next PWM update event
  void setEnabled(bool e) { pend_en = pend_hi = pend_lo = e ? 7 : 0; }
  void setPhaseEnable(int mask) { pend_en = pend_hi = pend_lo = mask & 7; }  // bit x: phase x switching (0: both MOSFETs off)
  // 6PWM driver: the two MOSFETs of a phase are commanded apart. Bit x of hi / lo: the high / low side of phase x
  // switches with its duty; 0: it stays off (with only one of them, its body diode does the rest).
  void setGates(int hi, int lo) { pend_hi = hi & 7; pend_lo = lo & 7; pend_en = pend_hi | pend_lo; }
  // dead time made by two compare values (duty - td and duty + td) instead of the timer's dead time generator: it is
  // still there at duty 0 and 1, where the generator has no edge to delay
  void setSplitCompare(bool on) { split_compare = on; }
  // what each MOSFET of phase x does in the current period: share of the period it conducts, and the shortest time
  // between one switching off and the other switching on [s] (0: only one of them switches)
  void gates(int x, double& high, double& low, double& dead) const;
  bool enabled() const { return en != 0; }
  bool phaseEnabled(int x) const { return en >> x & 1; }
  double duty(int x) const { return D[x]; }    // duty applied in the current period (0..1)
  // PWM frequency and dead time as configured by the driver (takes effect at the next period)
  void configure(double fpwm, double td) { P.fpwm = fpwm; P.td = td; Ts = 1.0 / fpwm; tdf = (P.td + P.tsw) / Ts; }
  void retime() { tdf = (P.td + P.tsw) / Ts; }  // after a change of P.tsw (per leg values: read at each period)
  // the legs are switched from outside (the outputs of a simulated timer) from now on, no PWM period of the model's own.
  // st: 1 high side on, 0 low side on, 2 both off; duty: for the trace only; mask: legs enabled
  void setLegs(const int* st, const double* duty, int mask) {
    ext = true; en = en_hi = en_lo = mask;
    for (int x = 0; x < 3; x++) { st_ext[x] = st[x]; D[x] = duty[x]; }
  }
  bool ext = false;
  bool pause = false;  // set by onHall / onEnc with setLegs(): advance() stops there, the caller first deals with the edge
  void advance(double dt);                     // run the model for dt seconds
  double time() const { return t; }
  // current sense: phase currents sampled at the start of the period (low sides on) + noise
  double adc_a = 0, adc_b = 0, adc_c = 0;
  // last complete set of conversions, as the end of conversion interrupt copies it (adc window or adc_shunt only):
  // reading, and true current of the phase at the instant of its sample
  double adc_last[3] = {0, 0, 0}, adc_true[3] = {0, 0, 0};
  long nconv = 0;  // ADC conversions made so far (one per period, or one per adc window event)
  // true state
  double id = 0, iq = 0, th = 0, w = 0, te = 0;
  double idl = 0, iql = 0;  // currents in the inductive part of the eddy branches (ed, eq)
  double idl2 = 0, iql2 = 0;  // the same, second part (ed2, eq2)
  double iq_acc = 0, i2_acc = 0;  // integrals of iq and id^2 + iq^2 over time (averages over any interval)
  double vper[3] = {0, 0, 0};  // node voltages averaged over the last PWM period (a filtered phase divider reads this)
  double vc = 0;  // voltage of the bus capacitor behind its series resistance
  double vb = 0, isup = 0, isup_acc = 0;  // bus voltage, supply current (+: from the supply) and its integral
  double e_av = 0;  // energy the MOSFETs took by clamping the bus at vbr [J]
  bool braking = false;  // the brake resistor conducts
  double e_brake = 0;    // energy it turned into heat [J]
  Energy energy;
  double energyMissing() const { return energy.missing() - e_brake - e_av; }  // 0 in a right model
  Bms bms;
  Heat heat;
  void phaseCurrents(double& a, double& b, double& c) const;
  double mechAngle() const { return th / P.pp; }
  int hallCode() const { return hall; }      // bits A=4, B=2, C=1
  int encA() const { return enc_q >= 2; }    // quadrature A B per count mod 4: 00 01 11 10
  int encB() const { return enc_q == 1 || enc_q == 2; }
  void (*onEnc)(int which) = nullptr;        // called at each encoder edge, which = 0 (A), 1 (B)
  long enc_count = 0;
  void (*onHall)(int which) = nullptr;       // called at the edge time, which = 0 (A), 1 (B), 2 (C)
  long hall_edges = 0;
  struct Edge { double t; int code; };
  std::vector<Edge> edges;  // every hall code change (time, new code)
  std::vector<PlantSample> rec;
  PlantParams P;
  // scope: one whole PWM period recorded on request (page view of the half-bridges); read only, no effect on the
  // model. scope_req: record the next period; scope_ready once it is complete. Times from the period start [s].
  struct ScopePt { float t, v[3], i[3]; int8_t st[3]; };  // node voltages, phase currents, 1 high / 0 low / 2 both off
  bool scope_req = false, scope_on = false, scope_ready = false;
  std::vector<ScopePt> scope;
  double scope_D[3] = {0, 0, 0}, scope_Ts = 0, scope_tdf = 0, scope_vb = 0, scope_adc[3] = {0, 0, 0};
  int scope_en = 0, scope_nadc = 0;

 private:
  void newPeriod();
  void scopePush(const double* ii, const int* st);
  bool adcWindow() const { return P.adc_shunt || P.adc_sp < 1 || P.adc_tsamp > 0 || P.adc_tconv > 0 || P.adc_tau > 0 || P.adc_ring != 0; }
  void adcSample(int k);
  double shuntReading(int k, double i) const;
  double adc_i[3] = {0, 0, 0};
  double ev_t[3] = {0, 0, 0}, d_prev[3] = {.5, .5, .5}, adc_hold = 0;
  int ev_n = 0, ev_i = 0;
  void sub(double h, const int* st);
  double busNode(double h, double ibus);
  void busStep(double h, double ibus);
  double stored() const;
  void account(double h, const double* i0, const double* i1, const int* st, double w0, double v0, double fr);
  // state equations without the terminal voltages (d/dt of the currents), back-EMF, rotation of the axes, torque
  struct Elec { double cs, sn, Ld, Lq, did, diq, didl = 0, diql = 0, didl2 = 0, diql2 = 0, emd, emq, rd, rq, te, gdd = 0, gdq = 0, gqq = 0; };
  Elec elec(double id, double iq, double idl, double iql, double idl2, double iql2, double th, double we) const;
  bool eddy2() const { return P.ed2 > 0 || P.eq2 > 0; }
  bool eddy() const { return P.ed > 0 || P.eq > 0 || eddy2(); }
  double saturate(Elec& e, double id_, double iq_) const;
  double satAir() const { return std::min(P.lair, (1 - std::min(P.lsat, 0.99)) / 2); }
  double satK(double Ld, double Lq) const {
    const double a = satAir();
    return (1 / square((1 - std::min(P.lsat, 0.99) - a) / (1 - a)) - 1) * 2 / ((Ld + Lq) * P.isat * P.isat);
  }
  static double square(double x) { return x * x; }
  void freeNodes(const Elec& e, double* v, bool* nofl, bool clamp) const;
  void zeroCurrents(const bool* z);
  void trig() const;
  void phaseCurrents_(double& a, double& b, double& c) const;
  double cogging(double x) const;
  // the three cogging lines (amplitude, lines per turn, phase), sine and cosine at the rotor angle, computed once per angle
  void cogTrig() const;
  mutable double th_cog = NAN, sn_cog[3] = {0, 0, 0}, cs_cog[3] = {0, 0, 0};
  double psi() const { return 1 / (P.kv * 1.7320508075688772 * 0.104719755) / P.pp; }  // flux of the magnets
  double psi_now = 0;  // the same, for the steps of one advance()
  double t_diode[3] = {0, 0, 0}, e_coss = 0;  // last step: share with a body diode conducting; energy lost by charging the nodes hard [J]
  mutable double th_trig = NAN, cs_th = 1, sn_th = 0;
  double t = 0, Ts, tdf, per_end = 0, rec_next = 0;
  double D[3] = {.5, .5, .5}, Dp[3] = {.5, .5, .5}, vn[3] = {0, 0, 0}, vsum[3] = {0, 0, 0}, vsum_t = 0;
  int en = 0, pend_en = 0;
  int en_hi = 0, en_lo = 0, pend_hi = 0, pend_lo = 0;
  bool split_compare = false;
  double g_hh[3] = {0, 0, 0}, g_ll[3] = {1, 1, 1};  // compare values of the current period (newPeriod)
  struct Seg { double a, b; int st[3]; };
  std::vector<Seg> segs;
  int st_ext[3] = {2, 2, 2};
  size_t si = 0;
  double low_ok[3] = {0, 0, 0}, qres[3] = {0, 0, 0};  // tasym: end of a dead time that runs into the next period; qboot: charge left
  uint32_t seed;
  double gauss();
  int hall = -1;
  // no hall edge while the angle [electrical deg] is less than hall_slack away from hall_at (< 0: not known)
  double hall_at = 0, hall_slack = -1;
  double hjr[3] = {0, 0, 0}, hjf[3] = {0, 0, 0};  // random offsets of the next rising / falling edge of each hall (hjit)
  void updateHall();
  void updateEnc();
  double th_start = 0;
  int enc_q = 0;
};
