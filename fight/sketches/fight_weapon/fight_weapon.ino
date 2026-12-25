// Spinning weapon of a robot, direct drive: 5065 outrunner (7 pole pairs), 10 cells in series (36 V).
// SENSORLESS 0: hall sensors; 1: MXLEMMING observer of Arduino-FOC-drivers, starts in velocity open loop at target 0.
// The commands choose the type of control: MC0 torque / MC1 velocity / MC3 velocity open loop, MLC current limit [A].
#include <SimpleFOC.h>
#include "../bus_guard.h"
#include <encoders/MXLEMMING_observer/MXLEMMINGObserverSensor.h>

BLDCMotor motor = BLDCMotor(7, 0.030f, 294, 0.000013f);
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);
#if SENSORLESS
MXLEMMINGObserverSensor sensor = MXLEMMINGObserverSensor(motor);
#else
HallSensor sensor = HallSensor(2, 3, 4, 7);
void doA() { sensor.handleA(); }
void doB() { sensor.handleB(); }
void doC() { sensor.handleC(); }
#endif
// 12 mV/A on a 3.3 V, 12 bit ADC: +-137 A
InlineCurrentSense current_sense = InlineCurrentSense(12.0f, A0, A2);
// bus voltage: divider by 24.2, 3.3 V, 12 bit. V<cut>, T<fades from>, Z<no braking from> [V]
BusGuard guard = BusGuard(17, 24.2f * 3.3f / 4096);
void onBus() { guard.watchdog(motor); }
Commander command = Commander(Serial);
void doCut(char* cmd) { command.scalar(&guard.v_cut, cmd); }
void doTaper(char* cmd) { command.scalar(&guard.v_taper, cmd); }
void doZero(char* cmd) { command.scalar(&guard.v_zero, cmd); }
void doMotor(char* cmd) { command.motor(&motor, cmd); }

void setup() {
  Serial.begin(115200);
  sensor.init();
#if !SENSORLESS
  sensor.enableInterrupts(doA, doB, doC);
#endif
  motor.linkSensor(&sensor);
  driver.voltage_power_supply = 36;
  driver.init();
  motor.linkDriver(&driver);
  current_sense.linkDriver(&driver);
  current_sense.init();
  motor.linkCurrentSense(&current_sense);
  motor.voltage_sensor_align = 0.6f;
  motor.foc_modulation = FOCModulationType::SpaceVectorPWM;
  motor.torque_controller = TorqueControlType::foc_current;
#if SENSORLESS
  motor.controller = MotionControlType::velocity_openloop;
  motor.sensor_direction = Direction::CW;
  motor.zero_electric_angle = 0;
#else
  motor.controller = MotionControlType::torque;
#endif
  motor.PID_velocity.P = 0.5f;
  motor.PID_velocity.I = 1;
  motor.PID_velocity.D = 0;
  motor.PID_velocity.output_ramp = 0;
  motor.LPF_velocity.Tf = 0.005f;
  motor.current_limit = 20;
  motor.voltage_limit = 20.7f;  // 36 V / sqrt(3)
  motor.velocity_limit = 3000;
  motor.useMonitoring(Serial);
  motor.tuneCurrentController(500);
  motor.PID_current_q.output_ramp = motor.PID_current_d.output_ramp = 0;
  motor.init();
  motor.initFOC();
  motor.target = 0;
  command.add('M', doMotor, "motor");
  command.add('V', doCut, "bus: cut");
  command.add('T', doTaper, "bus: braking fades from");
  command.add('Z', doZero, "bus: no braking from");
  attachInterrupt(17, onBus, RISING);
  Serial.println(F("Motor ready."));
}

void loop() {
  motor.loopFOC();
  motor.move();
  guard.run(motor);
  command.run();
}
