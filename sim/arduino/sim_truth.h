// For the test sketches of this repository (sketches/targeted*): the true state of the simulated motor and driver at
// this instant, in the frame a correct library finds, whatever way the motor wires are connected (sim/hal.cpp).
#pragma once
struct SimTruth {
  double t;              // time since power-up [s]
  double ia, ib, ic;     // currents of the driver legs A, B, C [A] (stepper: coil A, coil B, 0)
  double id, iq;         // currents in the rotor frame [A]
  double angle_el;       // electrical angle [rad], not wrapped: 0 = rotor d axis on leg A
  double speed;          // mechanical speed [rad/s], positive = the direction a positive q voltage turns
};
SimTruth sim_truth();
double sim_cfg(const char* key, double def);  // a value of the scenario file
void sim_load(double nm);                      // braking load torque from now on [N m] (a large one holds the rotor)
void sim_clock_skip(double s);                 // the clock of the board (micros, millis) jumps ahead, nothing else moves
void sim_magnet(double turns, double turns_per_s);  // the magnet of the angle sensors turns so, whatever the motor does
double sim_magnet_turns();                     // its true angle now [turns], not wrapped
bool sim_magnetic_fault(const char* key, double v);  // a fault of sim/magnetic.h now (i2c_lost, pwm_lost...)
void sim_end();                               // ends the run now (files written)
