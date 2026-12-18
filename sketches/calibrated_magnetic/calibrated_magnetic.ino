// Feature test: CalibratedSensor of Arduino-FOC-drivers (src/encoders/calibrated). The library example
// velocity_control (SPI magnetic) with the sensor wrapped in a CalibratedSensor, calibrated in setup() as in the
// drivers example encoders/calibrated_sensor/calibrated (calibrate(), then the calibrated sensor linked and
// initFOC()). Command 'S': S0 links the raw sensor, S1 the calibrated one, so a scenario compares both on the same
// run. The simulated magnet can be off-centre (mag_ecc: once-per-turn angle error) for the calibration to correct.
#include <SimpleFOC.h>
#include "encoders/calibrated/CalibratedSensor.h"

MagneticSensorSPI sensor = MagneticSensorSPI(AS5147_SPI, 10);
BLDCMotor motor = BLDCMotor(11);
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);
CalibratedSensor sensor_calibrated = CalibratedSensor(sensor);

float target_velocity = 0;
Commander command = Commander(Serial);
void doTarget(char* cmd) { command.scalar(&target_velocity, cmd); }
void doSensor(char* cmd) {
  float calibrated;
  command.scalar(&calibrated, cmd);
  motor.linkSensor(calibrated == 0 ? (Sensor*)&sensor : (Sensor*)&sensor_calibrated);
}

void setup() {
  Serial.begin(115200);
  SimpleFOCDebug::enable(&Serial);
  sensor.init();
  motor.linkSensor(&sensor);
  driver.voltage_power_supply = 12;
  driver.init();
  motor.linkDriver(&driver);
  motor.controller = MotionControlType::velocity;
  motor.PID_velocity.P = 0.2f;
  motor.PID_velocity.I = 20;
  motor.PID_velocity.D = 0;
  motor.voltage_limit = 6;
  motor.PID_velocity.output_ramp = 1000;
  motor.LPF_velocity.Tf = 0.01f;
  motor.useMonitoring(Serial);
  motor.init();
  sensor_calibrated.voltage_calibration = 3;
  sensor_calibrated.calibrate(motor);
  motor.linkSensor(&sensor_calibrated);
  motor.initFOC();
  command.add('T', doTarget, "target velocity");
  command.add('S', doSensor, "raw (S0) or calibrated (S1) sensor");
  Serial.println(F("Motor ready."));
  _delay(1000);
}

void loop() {
  motor.loopFOC();
  motor.move(target_velocity);
  command.run();
}
