// The class LinearHall of Arduino-FOC-drivers (suite/targeted.py, docs/targeted.md): two linear hall sensors read by the ADC.
// Two uses, chosen by the scenario file (sim_cfg):
//   group 140: angle and speed read from a magnet that the test moves (sim_magnet), no motor
//   else:      a motor whose centres and direction are found by LinearHall::init(&motor) and initFOC(), then turned:
//              the sketch sketches/targeted, with this sensor
// lin_deg: 60, 90 or 120 electrical degrees between the sensors; lin_pp: pole pairs of the ring in front of them
#include <SimpleFOC.h>
#include <SimpleFOCDrivers.h>
#include <encoders/linearhall/LinearHall.h>

#define LINEAR_HALL
static Sensor* linearHall();
static void linearHallCentres(FOCMotor* motor);
static bool linearHallReading();
#include "../targeted/targeted.ino"

static LinearHall* halls;
static LinearHall::SensorSpacing spacing() {
  const int deg = (int)sim_cfg("lin_deg", 90);
  return deg == 60 ? LinearHall::_60 : deg == 120 ? LinearHall::_120 : LinearHall::_90;
}
static Sensor* linearHall() { return halls = new LinearHall(A3, A4, (int)sim_cfg("lin_pp", 1), spacing()); }

// the motor makes a turn, the centres and the sizes of the two waves are found
static void linearHallCentres(FOCMotor* m) {
  halls->init(m);
  const double a = sim_cfg("lin_mid_a", 512), b = sim_cfg("lin_mid_b", 512), ratio = sim_cfg("lin_amp_a", 200) / sim_cfg("lin_amp_b", 200);
  const double tol = 2 + 4 * sim_cfg("an_noise", 0);
  check(within(halls->centerA, a, tol) && within(halls->centerB, b, tol), "centres", "found %d and %d, true %g and %g (tolerance %g)",
        halls->centerA, halls->centerB, a, b, tol);
  check(within(halls->amplitude_ratio, ratio, 0.03), "ratio of the two waves", "found %.3f, true %.3f", halls->amplitude_ratio, ratio);
}

// ------------------------------------------------------------------------------------------ without a motor
static void place(double turns, double speed) { sim_magnet(turns, speed); }
struct Turned { double worst = 0, speed = 0, mechanical = 0; };
// the magnet turns at an exact speed for s seconds, one reading every loop_us: the change of the angle since the start
static Turned turned(double from, double turns_per_s, double s, double loop_us, double tol_speed_from = 0.05) {
  Turned r;
  static LinearHall* h;
  delete h;
  h = new LinearHall(A3, A4, (int)sim_cfg("lin_pp", 1), spacing());
  place(from, 0);
  h->init((int)sim_cfg("lin_mid_a", 512), (int)sim_cfg("lin_mid_b", 512), sim_cfg("lin_amp_a", 200) / sim_cfg("lin_amp_b", 200));
  h->update();
  const double a0 = h->getPreciseAngle() / _2PI;
  place(from, turns_per_s);
  double sum = 0;
  long n = 0;
  const double t0 = sim_truth().t;
  while (sim_truth().t - t0 < s) {
    const double t = sim_truth().t;
    h->update();
    // these sensors count down when the magnet turns forward. The two are read one after the other: the angle is of between
    const double truth = -(sim_magnet_turns() - from), read = h->getPreciseAngle() / _2PI - a0;
    r.worst = max(r.worst, fabs(read - truth));
    const double v = h->getVelocity() / _2PI;
    if (sim_truth().t - t0 > tol_speed_from) sum += v, n++;
    const double m = h->getMechanicalAngle();
    if (m < 0 || m > _2PI + 1e-5) r.mechanical = m;
    const double left = loop_us - (sim_truth().t - t) * 1e6;
    if (left > 1) delayMicroseconds((unsigned)left);
  }
  r.speed = n ? -sum / n : 0;
  return r;
}
static bool linearHallReading() {
  if ((int)sim_cfg("group", 0) != 140) return false;
  keep_on = true;  // every check is made
  const double pp = sim_cfg("lin_pp", 1), amp = min(sim_cfg("lin_amp_a", 200), sim_cfg("lin_amp_b", 200));
  // one count of the ADC on each wave [electrical turn], the step of the centres (whole counts), and the angle made between two readings
  const double grain = (2.5 + 5 * sim_cfg("an_noise", 0)) / amp / (2 * M_PI) * 2 / pp;
  char name[120];
  auto judge = [&](const char* kind, double speed, double from, double s, double loop_us) {
    const Turned r = turned(from, speed, s, loop_us);
    const double tol = grain + fabs(speed) * 40e-6;
    snprintf(name, sizeof name, "LinearHall: position [%s]", kind);
    check(r.worst < tol, name, "%.2f turn/s from %.3f turn, a reading every %g us: up to %.4f turn away (tolerance %.4f)", speed, from, loop_us, r.worst, tol);
    snprintf(name, sizeof name, "LinearHall: angle in one turn [%s]", kind);
    check(r.mechanical == 0, name, "%.6f rad", r.mechanical);
    snprintf(name, sizeof name, "LinearHall: speed [%s]", kind);
    check(fabs(r.speed - speed) < 0.01 * fabs(speed) + 2 * grain / s, name, "%.4f turn/s, true %.4f", r.speed, speed);
  };
  for (double way : {1.0, -1.0}) for (double from : {0.0, 0.3, 0.77}) {
    judge("usual", way * 2, from, 1.5, 200);
    judge("slow", way * 0.05, from, 1, 1000);
    // 144 electrical degrees between two readings: beyond 180 an electrical turn is lost. And 0.15 turn: the base class Sensor
    // counts the turns up to 0.2
    judge("high speed", way * min(0.4 / pp, 0.15) / 1000e-6, from, 0.5, 1000);
    judge("many turns", way * 20, from, 5, 1000 / pp);
  }
  // at rest and trembling on the limit between two electrical turns, all around the magnet
  double worst = 0, at = 0;
  LinearHall h(A3, A4, (int)pp, spacing());
  for (int k = 0; k < 64; k++) {
    const double turn = (k + 0.5 * (k & 1)) / 64 / pp;
    place(turn, 0);
    h.init((int)sim_cfg("lin_mid_a", 512), (int)sim_cfg("lin_mid_b", 512), sim_cfg("lin_amp_a", 200) / sim_cfg("lin_amp_b", 200));
    h.update(); 
    const double a0 = h.getPreciseAngle() / _2PI;
    for (int j = 0; j < 200; j++) {
      const double away = 0.01 / pp * ((j * 7) % 13 - 6);
      place(turn + away, 0);
      h.update();
      const double e = h.getPreciseAngle() / _2PI - a0 + away;
      if (fabs(e) > fabs(worst)) worst = e, at = turn;
    }
  }
  check(fabs(worst) < grain * 1.5, "LinearHall: position [vibration]", "%.4f turn away at %.3f turn (tolerance %.4f)", worst, at, grain * 1.5);
  Serial.println("DONE");
  sim_end();
  return true;
}
