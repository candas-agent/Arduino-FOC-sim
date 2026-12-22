// Feature test: the start-up routines of initFOC() on any simulated motor. One sketch, set at build time
// (tests/examples.yaml, `defines`) for the motor's pole pairs and supply, the sensor and the current sense, so that
// the sensor alignment (direction, zero electric angle), the encoder index search and the current sense alignment run
// on motors other than the 11 pole pair gimbal motor the library examples are written for.
//   POLE_PAIRS, SUPPLY_V, ALIGN_V (motor.voltage_sensor_align), INDEX_SEARCH_V (motor.velocity_index_search), VOLTAGE_LIMIT, CURRENT_LIMIT, VEL_P, VEL_I
//   SENSOR_MAGNETIC (MagneticSensorSPI AS5147 on pin 10) | SENSOR_ENCODER=<lines per turn> (Encoder(2, 3, ..., A1),
//   index on a pin-change listener) | SENSOR_HALL (HallSensor(2, 3, 4, POLE_PAIRS), interrupts)
//   CUR_P, CUR_I: current loop gains (library defaults if not set)
//   CS_MV_PER_A: InlineCurrentSense(CS_MV_PER_A, A0, A2) and foc_current torque control (else voltage torque control)
//   CS_THREE_PHASES: phase C measured too, on A3
// Commander 'M' (all motor commands, e.g. MFR = initFOC again), velocity mode, target 0.
#include <SimpleFOC.h>
#ifdef SENSOR_ENCODER
#include <PciManager.h>
#include <PciListenerImp.h>
#endif

#ifndef POLE_PAIRS
#define POLE_PAIRS 11
#endif
#ifndef SUPPLY_V
#define SUPPLY_V 12
#endif
#ifndef ALIGN_V
#define ALIGN_V 3
#endif
#ifndef VOLTAGE_LIMIT
#define VOLTAGE_LIMIT 6
#endif
#ifndef CURRENT_LIMIT
#define CURRENT_LIMIT 2
#endif
#ifndef INDEX_SEARCH_V
#define INDEX_SEARCH_V 3
#endif
#ifndef VEL_P
#define VEL_P 0.2f
#endif
#ifndef VEL_I
#define VEL_I 2
#endif

BLDCMotor motor = BLDCMotor(POLE_PAIRS);
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);

#if defined(SENSOR_MAGNETIC)
MagneticSensorSPI sensor = MagneticSensorSPI(AS5147_SPI, 10);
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
#else
#error "define SENSOR_MAGNETIC, SENSOR_ENCODER=<lines> or SENSOR_HALL"
#endif

#ifdef CS_THREE_PHASES
InlineCurrentSense current_sense = InlineCurrentSense((float)CS_MV_PER_A, A0, A2, A3);
#elif defined(CS_MV_PER_A)
InlineCurrentSense current_sense = InlineCurrentSense((float)CS_MV_PER_A, A0, A2);
#endif

Commander command = Commander(Serial);
void doMotor(char* cmd) { command.motor(&motor, cmd); }

void setup() {
  Serial.begin(115200);
  sensor.init();
#if defined(SENSOR_ENCODER)
  sensor.enableInterrupts(doA, doB);
  PciManager.registerListener(&listenerIndex);
#elif defined(SENSOR_HALL)
  sensor.enableInterrupts(doA, doB, doC);
#endif
  motor.linkSensor(&sensor);
  driver.voltage_power_supply = SUPPLY_V;
  driver.init();
  motor.linkDriver(&driver);
#ifdef CS_MV_PER_A
  current_sense.linkDriver(&driver);
  current_sense.init();
  motor.linkCurrentSense(&current_sense);
  motor.torque_controller = TorqueControlType::foc_current;
#endif
#ifdef CUR_P  // current loop gains (d and q) for a motor far from the library defaults
  motor.PID_current_q.P = motor.PID_current_d.P = CUR_P;
  motor.PID_current_q.I = motor.PID_current_d.I = CUR_I;
#endif
  motor.voltage_sensor_align = ALIGN_V;
  motor.velocity_index_search = INDEX_SEARCH_V;
  motor.controller = MotionControlType::velocity;
  motor.PID_velocity.P = VEL_P;
  motor.PID_velocity.I = VEL_I;
  motor.PID_velocity.D = 0;
  motor.LPF_velocity.Tf = 0.01f;
  motor.voltage_limit = VOLTAGE_LIMIT;
  motor.current_limit = CURRENT_LIMIT;
  motor.velocity_limit = 100;
  motor.useMonitoring(Serial);
  motor.init();
  motor.initFOC();
  motor.target = 0;
  command.add('M', doMotor, "motor");
  Serial.println(F("Motor ready."));
  _delay(1000);
}

void loop() {
  motor.loopFOC();
  motor.move();
  command.run();
}
