// Phased scenario sketch (tests/phased.yaml): one sketch for every motor, sensor, driver and current sense of the
// phased suite, set at build time; the phases (auto-tuning, torque, velocity, angle, feed-forward, limits) are run at
// run time by script lines that call the library directly ("code" drive), or by the same steps sent as Commander
// commands ("commander" drive): both must give the same result.
//
// Build settings (-D, written by suite/phased.py):
//   MOTOR_STEPPER (else BLDC), POLE_PAIRS, SUPPLY_V, ALIGN_V, VOLTAGE_LIMIT, CURRENT_LIMIT, VELOCITY_LIMIT
//   MOTOR_R, MOTOR_KV, MOTOR_L: motor values in the BLDCMotor constructor (observer only)
//   SENSOR_HALL (+ SENSOR_SMOOTHING: behind a SmoothingSensor) | SENSOR_ENCODER=<lines> (with index) | SENSOR_MAGNETIC (SPI)
//   | SENSOR_MAGNETIC_I2C | SENSOR_MAGNETIC_ANALOG | SENSOR_MAGNETIC_PWM | SENSOR_OBSERVER (MXLEMMING, Arduino-FOC-drivers)
//   | SENSOR_NONE (open loop)
//   DRIVER_3PWM | DRIVER_2PWM | DRIVER_4PWM | DRIVER_HYBRID (stepper on a 3PWM driver)
//   CS_MV_PER_A: inline current sense (else none) on phases A and B, or CS_PHASES_AC | CS_PHASES_BC | CS_PHASES_ABC
//   CS_LOW_SIDE: low-side current sense instead of inline; DRIVER_LIMIT: driver.voltage_limit (else the supply)
//   CUR_P, CUR_I, CUR_TF: current loop; VEL_P, VEL_I, VEL_TF: velocity loop; ANGLE_P: angle loop (cascade); computed
//   from the motor values by suite/phased.py
// Run settings (scenario file, read with sim_cfg): start_phase (> 0: the sensor alignment is skipped, the true
// direction and zero angle true_dir / true_zero are used, as a stored calibration would be).
//
// Script lines (scenario "%..." lines; all numbers as text, read with atof as the Commander does):
//   rl <R> <L> <KV>       motor values (Commander: MR, MI, MK)
//   tune <Hz>             tuneCurrentController (MFC), then prints the current PI gains (MQP, MQI)
//   charac <V>            characteriseMotor (MFP), then prints R and L (MR, MI)
//   ctrl <n> / torque <n> updateMotionControlType / updateTorqueControlType (MC, MT)
//   target <x>            motor.target (M<x>)
//   lim <c|u|v> <x>       updateCurrentLimit / updateVoltageLimit / updateVelocityLimit (MLC, MLU, MLV)
//   pid <vp|vi|ap|ai|ad> <x>  PID_velocity.P / .I, P_angle.P / .I / .D (MVP, MVI, MAP, MAI, MAD)
//   move <dx>             motor.target += dx: an angle move from where the target is (no Commander command: the
//                         Commander only sets absolute targets, unknown to the scenario after the velocity phase)
//   ffv <x>               motor.feed_forward_velocity (no Commander command: always code)
//   ramp <rad/s>          the target moves at this rate, a little at every loop (no Commander command); 0 stops
#include <SimpleFOC.h>
#ifdef SENSOR_ENCODER
#include <PciManager.h>
#include <PciListenerImp.h>
#endif
#ifdef SENSOR_OBSERVER
#include <encoders/MXLEMMING_observer/MXLEMMINGObserverSensor.h>
#endif
#ifdef SENSOR_SMOOTHING
#include <encoders/smoothing/SmoothingSensor.h>
#endif

double sim_cfg(const char* k, double d);
bool sim_script_next(char* buf, int n);
void sim_check_hall(int state);

#if defined(DRIVER_HYBRID)
HybridStepperMotor motor = HybridStepperMotor(POLE_PAIRS);  // coils between legs A-C and B-C
#elif defined(MOTOR_STEPPER)
StepperMotor motor = StepperMotor(POLE_PAIRS);
#elif defined(SENSOR_OBSERVER)
// the observer reads the flux linkage from the motor's KV once, in its constructor: the values must be given here
// (setting KV_rating later, by code or Commander MK, does not reach the observer)
BLDCMotor motor = BLDCMotor(POLE_PAIRS, MOTOR_R, MOTOR_KV, MOTOR_L);
#else
BLDCMotor motor = BLDCMotor(POLE_PAIRS);
#endif

#if defined(DRIVER_2PWM)
int in1[] = {4, 7};    // coil A direction pins
int in2[] = {12, 13};  // coil B direction pins
StepperDriver2PWM driver = StepperDriver2PWM(5, in1, 6, in2, A3, A4);
#elif defined(DRIVER_4PWM)
StepperDriver4PWM driver = StepperDriver4PWM(9, 5, 10, 6, 8);
#else
// one enable pin per phase: Trapezoid_120 lets the third phase float (setPhaseState)
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8, 7, 12);
#endif

#if defined(SENSOR_MAGNETIC)
MagneticSensorSPI sensor = MagneticSensorSPI(AS5147_SPI, 10);
#elif defined(SENSOR_MAGNETIC_I2C)
MagneticSensorI2C sensor = MagneticSensorI2C(AS5600_I2C);
#elif defined(SENSOR_MAGNETIC_ANALOG)
MagneticSensorAnalog sensor = MagneticSensorAnalog(A1, 14, 1020);
#elif defined(SENSOR_MAGNETIC_PWM)
MagneticSensorPWM sensor = MagneticSensorPWM(2, 920, 4351, 128, 4223);  // AS5600 at 920 Hz
void doPWM() { sensor.handlePWM(); }
#elif defined(SENSOR_ENCODER)
Encoder sensor = Encoder(2, 3, SENSOR_ENCODER, A1);
void doA() { sensor.handleA(); }
void doB() { sensor.handleB(); }
void doIndex() { sensor.handleIndex(); }
PciListenerImp listenerIndex(sensor.index_pin, doIndex);
#elif defined(SENSOR_HALL)
HallSensor sensor = HallSensor(2, 3, 4, POLE_PAIRS);
void doA() { sensor.handleA(); }
void doB() { sensor.handleB(); }
void doC() { sensor.handleC(); }
#ifdef SENSOR_SMOOTHING
// the hall angle extrapolated between edges from the velocity (Arduino-FOC-drivers encoders/smoothing)
SmoothingSensor smooth(sensor, motor);
#endif
#elif defined(SENSOR_OBSERVER)
MXLEMMINGObserverSensor sensor = MXLEMMINGObserverSensor(motor);
#endif

#ifdef CS_MV_PER_A
#ifdef CS_LOW_SIDE
#define SENSE LowsideCurrentSense
#else
#define SENSE InlineCurrentSense
#endif
#if defined(CS_PHASES_AC)
SENSE current_sense = SENSE((float)CS_MV_PER_A, A0, _NC, A3);
#elif defined(CS_PHASES_BC)
SENSE current_sense = SENSE((float)CS_MV_PER_A, _NC, A2, A3);
#elif defined(CS_PHASES_ABC)
SENSE current_sense = SENSE((float)CS_MV_PER_A, A0, A2, A3);
#else
SENSE current_sense = SENSE((float)CS_MV_PER_A, A0, A2);
#endif
#endif

Commander command = Commander(Serial);
void doMotor(char* cmd) { command.motor(&motor, cmd); }

static void printGains() {
  Serial.print(F("gains q P: ")); Serial.print(motor.PID_current_q.P, 6);
  Serial.print(F(" I: ")); Serial.print(motor.PID_current_q.I, 6);
  Serial.print(F(" d P: ")); Serial.print(motor.PID_current_d.P, 6);
  Serial.print(F(" I: ")); Serial.println(motor.PID_current_d.I, 6);
}

// target ramp [rad/s] ("ramp" script line): the target moves a little at every loop, as a trajectory would
static float ramp_rate = 0;
static unsigned long ramp_us = 0;

// one script line, called where the Commander runs (end of loop())
static void script(char* line) {
  char* name = strtok(line, " ");
  if (!name) return;
  char* a = strtok(nullptr, " ");
  char* b = strtok(nullptr, " ");
  char* c = strtok(nullptr, " ");
  if (!strcmp(name, "rl")) {
    motor.phase_resistance = atof(a);
    motor.phase_inductance = atof(b);
    motor.axis_inductance = {motor.phase_inductance, motor.phase_inductance};
    motor.KV_rating = atof(c);
  } else if (!strcmp(name, "tune")) {
    Serial.print(F("tune: ")); Serial.println(motor.tuneCurrentController(atof(a)));
    printGains();
  } else if (!strcmp(name, "charac")) {
    Serial.print(F("charac: ")); Serial.println(motor.characteriseMotor(atof(a)));
    Serial.print(F("measured R: ")); Serial.print(motor.phase_resistance, 6);
    Serial.print(F(" L: ")); Serial.println(motor.phase_inductance, 9);
  } else if (!strcmp(name, "ctrl")) {
    motor.updateMotionControlType((MotionControlType)atoi(a));
  } else if (!strcmp(name, "torque")) {
    motor.updateTorqueControlType((TorqueControlType)atoi(a));
  } else if (!strcmp(name, "target")) {
    motor.target = atof(a);
  } else if (!strcmp(name, "lim")) {
    if (a[0] == 'c') motor.updateCurrentLimit(atof(b));
    else if (a[0] == 'u') motor.updateVoltageLimit(atof(b));
    else motor.updateVelocityLimit(atof(b));
  } else if (!strcmp(name, "pid")) {
    const float v = atof(b);
    if (!strcmp(a, "vp")) motor.PID_velocity.P = v;
    else if (!strcmp(a, "vi")) motor.PID_velocity.I = v;
    else if (!strcmp(a, "ap")) motor.P_angle.P = v;
    else if (!strcmp(a, "ai")) motor.P_angle.I = v;
    else if (!strcmp(a, "ad")) motor.P_angle.D = v;
  } else if (!strcmp(name, "move")) {
    motor.target += atof(a);
  } else if (!strcmp(name, "ramp")) {
    ramp_rate = atof(a);
    ramp_us = micros();
  } else if (!strcmp(name, "ffv")) {
    motor.feed_forward_velocity = atof(a);
  } else if (!strcmp(name, "print")) {  // investigation: library state
    Serial.print(F("state: ")); Serial.print(motor.shaft_velocity, 5); Serial.print(' ');
    Serial.print(motor.shaft_velocity_sp, 5); Serial.print(' '); Serial.print(motor.voltage.q, 5); Serial.print(' ');
    Serial.println(motor.current_sp, 5);
  } else {
    Serial.print(F("unknown script line: ")); Serial.println(name);
  }
}

void setup() {
  Serial.begin(115200);
  SimpleFOCDebug::enable(&Serial);
#ifndef SENSOR_NONE
  sensor.init();
#endif
#if defined(SENSOR_ENCODER)
  sensor.enableInterrupts(doA, doB);
  PciManager.registerListener(&listenerIndex);
#elif defined(SENSOR_HALL)
  sensor.enableInterrupts(doA, doB, doC);
#elif defined(SENSOR_MAGNETIC_PWM)
  sensor.enableInterrupt(doPWM);
#endif
#if defined(SENSOR_SMOOTHING)
  // phase correction: the constructor sets -30 electrical deg for a hall sensor; cfg smooth_phase [rad] overrides it
  // (investigation only)
  smooth.phase_correction = sim_cfg("smooth_phase", smooth.phase_correction);
  motor.linkSensor(&smooth);
#elif !defined(SENSOR_NONE)
  motor.linkSensor(&sensor);
#endif
  driver.voltage_power_supply = SUPPLY_V;
#ifdef DRIVER_LIMIT
  driver.voltage_limit = DRIVER_LIMIT;
#endif
  driver.init();
  motor.linkDriver(&driver);
#ifdef CS_MV_PER_A
  current_sense.linkDriver(&driver);
  current_sense.init();
  motor.linkCurrentSense(&current_sense);
#endif
  motor.PID_current_q.P = motor.PID_current_d.P = CUR_P;
  motor.PID_current_q.I = motor.PID_current_d.I = CUR_I;
  motor.LPF_current_q.Tf = motor.LPF_current_d.Tf = CUR_TF;
  motor.voltage_sensor_align = ALIGN_V;
  motor.velocity_index_search = 3;
  motor.torque_controller = TorqueControlType::voltage;
#ifdef SENSOR_NONE
  motor.controller = MotionControlType::velocity_openloop;
#elif defined(SENSOR_OBSERVER)
  motor.controller = MotionControlType::velocity_openloop;  // the observer has no angle at standstill
  motor.sensor_direction = Direction::CW;                     // no sensor alignment with the observer
  motor.zero_electric_angle = 0;
#else
  motor.controller = MotionControlType::velocity;
#endif
  motor.PID_velocity.P = VEL_P;
  motor.PID_velocity.I = VEL_I;
  motor.PID_velocity.D = 0;
  motor.LPF_velocity.Tf = VEL_TF;
  motor.P_angle.P = ANGLE_P;
#if defined(SENSOR_NONE) || defined(SENSOR_OBSERVER)
  // starts in velocity open loop, voltage torque, target 0: the open-loop voltage is the voltage limit, applied to
  // the still rotor; ALIGN_V is the motor's safe standstill voltage (the scenario raises the limit when it switches
  // to a current torque mode)
  motor.voltage_limit = ALIGN_V;
#else
  motor.voltage_limit = VOLTAGE_LIMIT;
#endif
  motor.current_limit = CURRENT_LIMIT;
  motor.velocity_limit = VELOCITY_LIMIT;
  motor.motion_downsample = 0;
#if !defined(SENSOR_NONE) && !defined(SENSOR_OBSERVER)
  // a run started at a later phase skips the sensor alignment: the true values, as a stored calibration
  if (sim_cfg("start_phase", 0) > 0) {
    motor.sensor_direction = sim_cfg("true_dir", 1) > 0 ? Direction::CW : Direction::CCW;
    motor.zero_electric_angle = sim_cfg("true_zero", 0);
#if defined(DRIVER_HYBRID) && defined(CS_MV_PER_A)
    current_sense.skip_align = true;  // the pins and signs given are the right ones: an alignment that fails stops initFOC()
#endif
  }
#endif
#if !defined(MOTOR_STEPPER) || defined(DRIVER_HYBRID)
  // modulation of the run (scenario value "modulation": 0 SinePWM, 1 SpaceVectorPWM, 2 Trapezoid_120, 3 Trapezoid_150)
  motor.foc_modulation = (FOCModulationType)(int)sim_cfg("modulation", 0);
#endif
  motor.init();
  motor.initFOC();
  motor.target = 0;
  command.add('M', doMotor, "motor");
  Serial.println(F("Phased sketch ready."));
}

void loop() {
  motor.loopFOC();
  if (ramp_rate != 0) {
    const unsigned long now = micros();
    motor.target += ramp_rate * (now - ramp_us) * 1e-6f;
    ramp_us = now;
  }
  motor.move();
#ifdef SENSOR_HALL
  sim_check_hall(sensor.hall_state);
#endif
  command.run();
  static char line[64];
  while (sim_script_next(line, sizeof line)) script(line);
}
