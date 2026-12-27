// Feature test: velocity control with the current calculated from the voltage and the phase resistance (no current
// sense): the velocity PI gives a current, turned into a voltage with the resistance; current limit below the voltage
// limit. simplefoc/Arduino-FOC#118: the limits of this mode were wrong before 4acf3d6. Same hardware as the
// velocity_control hall example.
#include <SimpleFOC.h>

// this torque mode is TorqueControlType::estimated_current; before v2.4 it was the voltage mode with a resistance given
template <class T> auto estimated(int) -> decltype(T::estimated_current) { return T::estimated_current; }
template <class T> T estimated(long) { return T::voltage; }

BLDCMotor motor = BLDCMotor(11);
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);
HallSensor sensor = HallSensor(2, 3, 4, 11);
void doA() { sensor.handleA(); }
void doB() { sensor.handleB(); }
void doC() { sensor.handleC(); }

float target_velocity = 0;
Commander command = Commander(Serial);
void doTarget(char* cmd) { command.scalar(&target_velocity, cmd); }

void setup() {
  Serial.begin(115200);
  sensor.init();
  sensor.enableInterrupts(doA, doB, doC);
  motor.linkSensor(&sensor);
  driver.voltage_power_supply = 12;
  driver.init();
  motor.linkDriver(&driver);
  motor.voltage_sensor_align = 3;
  motor.controller = MotionControlType::velocity;
  motor.PID_velocity.P = 0.2f / 5;   // the gains of the example, for a current
  motor.PID_velocity.I = 2.0f / 5;
  motor.PID_velocity.D = 0;
  motor.voltage_limit = 6;
  motor.PID_velocity.output_ramp = 1000;
  motor.LPF_velocity.Tf = 0.01f;
  // the feature under test: resistance of the simulated motor (tests/motors.yaml), 1 A = 5 V
  motor.torque_controller = estimated<TorqueControlType>(0);
  motor.phase_resistance = 5;
  motor.current_limit = 1;
  motor.useMonitoring(Serial);
  motor.init();
  motor.initFOC();
  command.add('T', doTarget, "target velocity");
  Serial.println(F("Motor ready."));
  _delay(1000);
}

void loop() {
  motor.loopFOC();
  motor.move(target_velocity);
  command.run();
}
