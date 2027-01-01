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
//   | DRIVER_6PWM (+ DRIVER_6PWM_SOFTWARE; DEAD_ZONE; simulated STM32 only)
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
//
// On a simulated STM32 or ESP32 (SIM_BOARD, suite/phased.py --board): the same sketch on the pins of that board.
#include <SimpleFOC.h>
#if defined(SIM_BOARD) && defined(ARDUINO_ARCH_ESP32)
#if defined(SIM_ESP32S3)
#define PIN_PWM_A 4
#define PIN_PWM_B 5
#define PIN_PWM_C 6
#define PIN_EN_A 7
#define PIN_EN_B 15
#define PIN_EN_C 16
#define PIN_CS_A 1
#define PIN_CS_B 2
#define PIN_CS_C 3
#define PIN_IN_A 17
#define PIN_IN_B 18
#define PIN_IN_C 8
#define PIN_SPI_CS 10
#define PIN_MAG_PWM 17
#define PIN_MAG_ANALOG 9
#define COIL_PINS 4, 5, 6, 21  // 4PWM: 1A, 1B, 2A, 2B; 2PWM: the first two
#define DIR_PINS_A 38, 39
#define DIR_PINS_B 40, 41
#define SIX_PINS 4, 5, 6, 21, 7, 15
#elif defined(SIM_ESP32C3)  // 15 pins in all; no 6PWM with its driver (docs/known-bugs.yaml)
#define PIN_PWM_A 5
#define PIN_PWM_B 6
#define PIN_PWM_C 7
#define PIN_EN_A 10
#define PIN_EN_B 20
#define PIN_EN_C 21
#define PIN_CS_A 0
#define PIN_CS_B 1
#define PIN_CS_C 2
#define PIN_IN_A 8
#define PIN_IN_B 9
#define PIN_IN_C 18
#define PIN_SPI_CS 4
#define PIN_MAG_PWM 8
#define PIN_MAG_ANALOG 3
#define COIL_PINS 5, 6, 7, 19
#define DIR_PINS_A 7, 19
#define DIR_PINS_B 18, 21
#define SIX_PINS 5, 6, 7, 19, 10, 20
#elif defined(SIM_ESP32C6)
#define PIN_PWM_A 18
#define PIN_PWM_B 19
#define PIN_PWM_C 20
#define PIN_EN_A 22
#define PIN_EN_B 23
#define PIN_EN_C 15
#define PIN_CS_A 0
#define PIN_CS_B 1
#define PIN_CS_C 2
#define PIN_IN_A 10
#define PIN_IN_B 11
#define PIN_IN_C 3
#define PIN_SPI_CS 5
#define PIN_MAG_PWM 10
#define PIN_MAG_ANALOG 4
#define COIL_PINS 18, 19, 20, 21
#define DIR_PINS_A 6, 7
#define DIR_PINS_B 12, 13
#define SIX_PINS 18, 19, 20, 21, 22, 23
#else
#define PIN_PWM_A 16
#define PIN_PWM_B 17
#define PIN_PWM_C 4
#define PIN_EN_A 13
#define PIN_EN_B 14
#define PIN_EN_C 12
#define PIN_CS_A 36
#define PIN_CS_B 39
#define PIN_CS_C 34
#define PIN_IN_A 25
#define PIN_IN_B 26
#define PIN_IN_C 27
#define PIN_SPI_CS 5
#define PIN_MAG_PWM 25
#define PIN_MAG_ANALOG 35
#define COIL_PINS 16, 17, 4, 2
#define DIR_PINS_A 32, 33
#define DIR_PINS_B 21, 22
#define SIX_PINS 16, 17, 4, 2, 13, 14
#endif
#elif defined(SIM_BOARD)
#ifdef BOARD_TIM2
#define PIN_PWM_A PA15
#define PIN_PWM_B PB3
#define PIN_PWM_C PB10
#else
#define PIN_PWM_A PA8
#define PIN_PWM_B PA9
#define PIN_PWM_C PA10
#endif
#define PIN_EN_A PB12
#define PIN_EN_B PB13
#define PIN_EN_C PB14
#if defined(STM32G4xx) || defined(STM32G0xx) || defined(STM32F0xx)  // the small packages have no PC0 to PC3, or not on the ADC
#define PIN_CS_A PA0
#define PIN_CS_B PA1
#define PIN_CS_C PA2
#elif defined(STM32F103xB)  // no PC0 to PC5 on its 48 pins; not PA0, channel 0 (docs/known-bugs.yaml)
#define PIN_CS_A PA1
#define PIN_CS_B PA2
#define PIN_CS_C PA3
#elif defined(GD32F1x0)  // the split hoverboard
#define PIN_CS_A PB1
#define PIN_CS_B PB0
#define PIN_CS_C PA0
#else
#define PIN_CS_A PC0
#define PIN_CS_B PC1
#ifdef STM32H7xx
#define PIN_CS_C PA3
#else
#define PIN_CS_C PC2
#endif
#endif
#define PIN_IN_A PB6
#define PIN_IN_B PB7
#define PIN_IN_C PB8
#define PIN_SPI_CS PA4
#define PIN_MAG_PWM PB6
#if defined(STM32G4xx) || defined(STM32G0xx) || defined(STM32F0xx) || defined(GD32F1x0)
#define PIN_MAG_ANALOG PA3
#elif defined(STM32F103xB)
#define PIN_MAG_ANALOG PA5
#elif defined(STM32H7xx)
#define PIN_MAG_ANALOG PC4
#else
#define PIN_MAG_ANALOG PC3
#endif
#define COIL_PINS PA8, PA9, PA10, PA11  // 4PWM: 1A, 1B, 2A, 2B; 2PWM: the first two
#define DIR_PINS_A PB14, PB15
#define DIR_PINS_B PB0, PB1
#ifdef DRIVER_6PWM_SOFTWARE  // no complementary outputs: the library makes the dead time with the duty cycles
#define SIX_PINS PA8, PA9, PA10, PA11, PC8, PC9
#elif defined(ARDUINO_B_G431B_ESC1)
#define SIX_PINS A_PHASE_UH, A_PHASE_UL, A_PHASE_VH, A_PHASE_VL, A_PHASE_WH, A_PHASE_WL
#else
#define SIX_PINS PA8, PB13, PA9, PB14, PA10, PB15
#endif
#else
#define PIN_PWM_A 9
#define PIN_PWM_B 5
#define PIN_PWM_C 6
#define PIN_EN_A 8
#define PIN_EN_B 7
#define PIN_EN_C 12
#define PIN_CS_A A0
#define PIN_CS_B A2
#define PIN_CS_C A3
#define PIN_IN_A 2
#define PIN_IN_B 3
#define PIN_IN_C 4
#define PIN_SPI_CS 10
#define PIN_MAG_PWM 2
#define PIN_MAG_ANALOG A1
#endif
#if defined(SENSOR_ENCODER) && !defined(SIM_BOARD)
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
#ifdef SIM_BOARD
int in1[] = {DIR_PINS_A};
int in2[] = {DIR_PINS_B};
StepperDriver2PWM driver = StepperDriver2PWM(PIN_PWM_A, in1, PIN_PWM_B, in2, PIN_EN_A, PIN_EN_B);
#else
int in1[] = {4, 7};    // coil A direction pins
int in2[] = {12, 13};  // coil B direction pins
StepperDriver2PWM driver = StepperDriver2PWM(5, in1, 6, in2, A3, A4);
#endif
#elif defined(DRIVER_4PWM) && defined(SIM_BOARD)
StepperDriver4PWM driver = StepperDriver4PWM(COIL_PINS, PIN_EN_A, PIN_EN_B);
#elif defined(DRIVER_4PWM)
StepperDriver4PWM driver = StepperDriver4PWM(9, 5, 10, 6, 8);
#elif defined(DRIVER_6PWM)
BLDCDriver6PWM driver = BLDCDriver6PWM(SIX_PINS);
#else
// one enable pin per phase: Trapezoid_120 lets the third phase float (setPhaseState)
BLDCDriver3PWM driver = BLDCDriver3PWM(PIN_PWM_A, PIN_PWM_B, PIN_PWM_C, PIN_EN_A, PIN_EN_B, PIN_EN_C);
#endif

#if defined(SENSOR_MAGNETIC)
MagneticSensorSPI sensor = MagneticSensorSPI(AS5147_SPI, PIN_SPI_CS);
#elif defined(SENSOR_MAGNETIC_I2C)
MagneticSensorI2C sensor = MagneticSensorI2C(AS5600_I2C);
#elif defined(SENSOR_MAGNETIC_ANALOG)
#ifdef ARDUINO_ARCH_ESP32  // its analogRead() has 12 bits instead of 10
MagneticSensorAnalog sensor = MagneticSensorAnalog(PIN_MAG_ANALOG, 4 * 14, 4 * 1020);
#else
MagneticSensorAnalog sensor = MagneticSensorAnalog(PIN_MAG_ANALOG, 14, 1020);
#endif
#elif defined(SENSOR_MAGNETIC_PWM)
MagneticSensorPWM sensor = MagneticSensorPWM(PIN_MAG_PWM, 920, 4351, 128, 4223);  // AS5600 at 920 Hz
void doPWM() { sensor.handlePWM(); }
#elif defined(SENSOR_ENCODER)
#ifdef SIM_BOARD
Encoder sensor = Encoder(PIN_IN_A, PIN_IN_B, SENSOR_ENCODER, PIN_IN_C);
#else
Encoder sensor = Encoder(2, 3, SENSOR_ENCODER, A1);
#endif
void doA() { sensor.handleA(); }
void doB() { sensor.handleB(); }
void doIndex() { sensor.handleIndex(); }
#ifndef SIM_BOARD
PciListenerImp listenerIndex(sensor.index_pin, doIndex);
#endif
#elif defined(SENSOR_HALL)
HallSensor sensor = HallSensor(PIN_IN_A, PIN_IN_B, PIN_IN_C, POLE_PAIRS);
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
#if defined(ARDUINO_B_G431B_ESC1)  // the shunts of the board, as in the example of the library
SENSE current_sense = SENSE(0.003f, -64.0f / 7.0f, A_OP1_OUT, A_OP2_OUT, A_OP3_OUT);
#elif defined(CS_PHASES_AC)
SENSE current_sense = SENSE((float)CS_MV_PER_A, PIN_CS_A, _NC, PIN_CS_C);
#elif defined(CS_PHASES_BC)
SENSE current_sense = SENSE((float)CS_MV_PER_A, _NC, PIN_CS_B, PIN_CS_C);
#elif defined(CS_PHASES_ABC)
SENSE current_sense = SENSE((float)CS_MV_PER_A, PIN_CS_A, PIN_CS_B, PIN_CS_C);
#else
SENSE current_sense = SENSE((float)CS_MV_PER_A, PIN_CS_A, PIN_CS_B);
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

#ifdef SIM_BOARD
static void connectMotor() {
  SimMotorPins p = {{PIN_PWM_A, PIN_PWM_B, PIN_PWM_C}, {PIN_EN_A, PIN_EN_B, PIN_EN_C}, {-1, -1, -1}, false, {-1, -1, -1, -1, -1, -1, -1}, -1};
#ifdef CS_MV_PER_A
  p.cs[0] = PIN_CS_A; p.cs[1] = PIN_CS_B; p.cs[2] = PIN_CS_C;
#endif
#ifdef CS_LOW_SIDE
  p.low_side = true;
#endif
#ifdef DRIVER_6PWM
  const int six[6] = {SIX_PINS};
  for (int k = 0; k < 3; k++) { p.pwm[k] = six[2 * k]; p.pwm_low[k] = six[2 * k + 1]; p.en[k] = -1; }
#endif
#if defined(DRIVER_2PWM) || defined(DRIVER_4PWM)
  const int coil[4] = {COIL_PINS};
  for (int k = 0; k < 3; k++) p.pwm[k] = -1;
  p.en[2] = -1;
#ifdef DRIVER_2PWM
  const int dir[4] = {DIR_PINS_A, DIR_PINS_B};
  for (int k = 0; k < 4; k++) { p.coil[k] = k < 2 ? coil[k] : -1; p.dir[k] = dir[k]; }
#else
  for (int k = 0; k < 4; k++) p.coil[k] = coil[k];
#endif
#endif
#ifdef ARDUINO_B_G431B_ESC1
  p.cs[0] = PA1; p.cs[1] = PA7; p.cs[2] = PB0;  // + inputs of the op-amps
  p.opamp = 16;
#endif
#if defined(SENSOR_HALL)
  p.in[0] = PIN_IN_A; p.in[1] = PIN_IN_B; p.in[2] = PIN_IN_C;
#elif defined(SENSOR_ENCODER)
  p.in[3] = PIN_IN_A; p.in[4] = PIN_IN_B; p.in[5] = PIN_IN_C;
#elif defined(SENSOR_MAGNETIC)
  p.spi_cs = PIN_SPI_CS;
#elif defined(SENSOR_MAGNETIC_I2C)
  p.i2c = true;
#elif defined(SENSOR_MAGNETIC_ANALOG)
  p.analog = PIN_MAG_ANALOG;
#elif defined(SENSOR_MAGNETIC_PWM)
  p.in[6] = PIN_MAG_PWM;
#endif
  simConnectMotor(p);
}
#endif

void setup() {
#ifdef SIM_BOARD
  connectMotor();
#endif
  Serial.begin(115200);
  SimpleFOCDebug::enable(&Serial);
#ifndef SENSOR_NONE
#if defined(STM32F411xE) && defined(SENSOR_MAGNETIC)  // the generic board of its core has SPI4 by default, not simulated
  SPI.setMOSI(PA7);
  SPI.setMISO(PA6);
  SPI.setSCLK(PA5);
#endif
  sensor.init();
#endif
#if defined(SENSOR_ENCODER) && defined(SIM_BOARD)
  sensor.enableInterrupts(doA, doB, doIndex);
#elif defined(SENSOR_ENCODER)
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
#ifdef DEAD_ZONE
  driver.dead_zone = DEAD_ZONE;
#endif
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
