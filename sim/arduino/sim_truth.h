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
struct SimLeg {          // what the two MOSFETs of a driver leg do in the current PWM period
  double high = 0, low = 0;  // share of the period each one conducts
  double dead = 0;           // shortest time between one switching off and the other on [s], 0 if only one switches
};
SimLeg sim_leg(int leg);  // leg 0, 1, 2 = A, B, C (three phase motor only)
double sim_low_side_current(int leg);          // true current of the leg when the ADC sampled the low-side reading held now [A]
double sim_cfg(const char* key, double def);  // a value of the scenario file
void sim_load(double nm);                      // braking load torque from now on [N m] (a large one holds the rotor)
void sim_clock_skip(double s);                 // the clock of the board (micros, millis) jumps ahead, nothing else moves
void sim_magnet(double turns, double turns_per_s);  // the magnet of the angle sensors turns so, whatever the motor does
double sim_magnet_turns();                     // its true angle now [turns], not wrapped
void sim_pin(int pin, int level);                // a signal that comes from outside the board: the level of the pin, with its interrupt
int sim_pin_mode(int pin);                      // the last pinMode() of the pin, -1: never set
bool sim_magnetic_fault(const char* key, double v);  // a fault of sim/magnetic.h now (i2c_lost, pwm_lost...)
void sim_end();                               // ends the run now (files written)
