// Two optional parts of the power stage model of plant.h, both off by default (then nothing changes in the results):
//   Bms   the protection board of a battery: opens the battery when a current or voltage limit lasts too long
//   Heat  losses and temperatures of the six MOSFETs
// The values of both depend on the parts of one board and battery. Those written here come from data sheets or are
// estimates, none is measured (docs/power.md says which): try a range, read trends and margins. Units: SI, deg C.
#pragma once
#include <algorithm>
#include <cmath>

struct BmsParams {
  // each protection: limit (0: none) and time it must last [s]. Currents at the battery, + = discharge
  double idis = 0, tdis = 0.1;     // discharge over-current
  double idis2 = 0, tdis2 = 0.01;  // second level, higher and faster
  double ichg = 0, tchg = 0.5;     // charge over-current (braking energy)
  double vmax = 0, tvmax = 1;      // voltage of the pack too high
  double vmin = 0, tvmin = 1;      // ... too low
  double tau = 1e-3;               // the current is measured through this filter: the PWM ripple does not count
};

class Bms {
 public:
  enum { DIS = 1, DIS2 = 2, CHG = 4, VMAX = 8, VMIN = 16 };
  int trip = 0;       // protections that tripped, for the rest of the run
  double t_trip = 0;  // first one [s]
  double i = 0;       // filtered current
  // the two MOSFETs of the protection board are back to back: a discharge fault still lets the current in through the
  // body diode of the open one, a charge fault still lets it out (diode drop not modelled)
  bool canDischarge() const { return !(trip & (DIS | DIS2 | VMIN)); }
  bool canCharge() const { return !(trip & (CHG | VMAX)); }
  void step(double h, double t, double ibat, double v, const BmsParams& p) {
    i += (ibat - i) * std::min(1.0, h / std::max(p.tau, h));
    test(0, DIS, p.idis > 0 && i > p.idis, p.tdis, h, t);
    test(1, DIS2, p.idis2 > 0 && i > p.idis2, p.tdis2, h, t);
    test(2, CHG, p.ichg > 0 && -i > p.ichg, p.tchg, h, t);
    test(3, VMAX, p.vmax > 0 && v > p.vmax, p.tvmax, h, t);
    test(4, VMIN, p.vmin > 0 && v < p.vmin, p.tvmin, h, t);
  }

 private:
  double since[5] = {0, 0, 0, 0, 0};
  void test(int k, int bit, bool over, double delay, double h, double t) {
    since[k] = over ? since[k] + h : 0;
    if (since[k] < delay || !over || (trip & bit)) return;
    if (!trip) t_trip = t;
    trip |= bit;
  }
};

// Energy account of a model, from the states at the start and end of each step only, apart from its equations: what comes
// from the supply is lost, used by the shaft or stored. Checked at the end of every run (sim/hal.cpp).
struct Energy {
  double in = 0, out = 0;       // from the supply; lost in the windings, transistors, diodes, friction and load [J]
  double first = 0, most = 0;   // stored at the start; the most ever stored [J]
  bool begun = false;
  void store(double e) { if (!begun) { first = e; begun = true; } most = std::max(most, e); now = e; }
  double missing() const { return in - out - (now - first); }
  double size() const { return std::fabs(in) + std::fabs(out) + most; }

 private:
  double now = 0;
};

struct HeatParams {
  bool on = false;
  // losses: conduction rds (plant) x (1 + rds_tc (Tj - 25)), body diode vf (plant), switching V i t / 2 at each edge
  double rds_tc = 0.006;            // rise of the on resistance [1/K]
  double ton = 400e-9, toff = 150e-9;  // voltage and current overlap at turn-on and turn-off [s]
  double qrr = 34e-9;               // reverse recovery charge of the body diode [C]
  // heat path of each MOSFET: junction - case (tab) - heatsink shared by the six - air
  double rjc = 0.75, cj = 0.015;    // junction to case [K/W], die [J/K]
  double rcs = 1.0, cc = 0.8;       // case to heatsink (insulating pad) [K/W], case [J/K]
  double rsa = 3.0, cs = 50;        // heatsink to air [K/W], heatsink [J/K]
  double tamb = 25;                 // air, and everything at power-up
};

class Heat {
 public:
  double tj[6], tc[6], ts;   // junctions and cases (leg A high, A low, B high...), heatsink [deg C]
  double e[6] = {0, 0, 0, 0, 0, 0};  // energy lost in each MOSFET [J]
  explicit Heat(const HeatParams& p) : ts(p.tamb) { for (int k = 0; k < 6; k++) tj[k] = tc[k] = p.tamb; }
  double hottest() const { return *std::max_element(tj, tj + 6); }
  // i: current of each leg, + = to the motor; st: 1 high side on, 0 low side on, 2 both off; v: bus voltage
  void step(double h, const double* i, const int* st, double v, double rds, double vf, const HeatParams& p) {
    double q[6] = {0, 0, 0, 0, 0, 0};  // energy lost in this step
    for (int x = 0; x < 3; x++) {
      const double a = std::fabs(i[x]);
      const int hi = 2 * x, lo = hi + 1;
      if (st[x] == 2) q[i[x] > 0 ? lo : hi] += a * vf * h;
      else {
        const int on = st[x] == 1 ? hi : lo;
        q[on] += a * a * rds * std::max(0.1, 1 + p.rds_tc * (tj[on] - 25)) * h;
        if (last[x] != 2 && last[x] != st[x]) {
          // the node changed side. The MOSFET that drives the current (high side for i > 0) switches it under the full
          // bus voltage; the other one takes over with its diode already conducting: no loss
          const int hard = i[x] > 0 ? hi : lo;
          const bool turn_on = (st[x] == 1) == (i[x] > 0);
          q[hard] += v * a * (turn_on ? p.ton : p.toff) / 2 + (turn_on && a > 0 ? v * p.qrr : 0);
        }
        last[x] = st[x];
      }
    }
    double to_sink = 0;
    for (int k = 0; k < 6; k++) {
      e[k] += q[k];
      const double jc = (tj[k] - tc[k]) / p.rjc, sk = (tc[k] - ts) / p.rcs;
      tj[k] += (q[k] - jc * h) / p.cj;
      tc[k] += (jc - sk) * h / p.cc;
      to_sink += sk;
    }
    ts += (to_sink - (ts - p.tamb) / p.rsa) * h / p.cs;
  }

 private:
  int last[3] = {2, 2, 2};  // side that was on last
};
