// Commander test sketch with current sense: the hardware of the library example current_control (11 pole pair
// gimbal motor, 12 V, Encoder(2, 3, 500), InlineCurrentSense(0.01 Ohm, x50, A0, A2)) driven by the Commander motor
// commands ("M...") as in full_control_serial. It starts in velocity mode, foc_current torque control, target 0.
// The scenarios switch the motion and torque modes of the library with these commands, including the newer ones:
// angle_nocascade (MC5), estimated_current (MT3, needs MR and MK first), the current loop auto-tuning (MFC<Hz>).
// Feed-forward has no Commander command: this sketch adds F (feed_forward_velocity [rad/s]), U (feed_forward_voltage.q
// [V]) and D (feed_forward_current.d [A]).
#include <SimpleFOC.h>

BLDCMotor motor = BLDCMotor(11);
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);
Encoder encoder = Encoder(2, 3, 500);
void doA() { encoder.handleA(); }
void doB() { encoder.handleB(); }
InlineCurrentSense current_sense = InlineCurrentSense(0.01f, 50.0f, A0, A2);

Commander command = Commander(Serial);
void doMotor(char* cmd) { command.motor(&motor, cmd); }
void doFFVelocity(char* cmd) { command.scalar(&motor.feed_forward_velocity, cmd); }
void doFFVoltageQ(char* cmd) { command.scalar(&motor.feed_forward_voltage.q, cmd); }
void doFFCurrentD(char* cmd) { command.scalar(&motor.feed_forward_current.d, cmd); }

void setup() {
  Serial.begin(115200);
  SimpleFOCDebug::enable(&Serial);
  encoder.init();
  encoder.enableInterrupts(doA, doB);
  motor.linkSensor(&encoder);
  driver.voltage_power_supply = 12;
  driver.init();
  motor.linkDriver(&driver);
  current_sense.linkDriver(&driver);
  current_sense.init();
  motor.linkCurrentSense(&current_sense);

  motor.torque_controller = TorqueControlType::foc_current;
  motor.controller = MotionControlType::velocity;
  // current loop as in the current_control example
  motor.PID_current_q.P = 5;
  motor.PID_current_q.I = 300;
  motor.PID_current_d.P = 5;
  motor.PID_current_d.I = 300;
  motor.LPF_current_q.Tf = 0.01f;
  motor.LPF_current_d.Tf = 0.01f;
  // velocity loop: output in amps
  motor.PID_velocity.P = 0.05f;
  motor.PID_velocity.I = 1;
  motor.PID_velocity.D = 0;
  motor.LPF_velocity.Tf = 0.01f;
  motor.P_angle.P = 20;
  motor.current_limit = 1;
  motor.voltage_limit = 12;
  motor.velocity_limit = 20;

  motor.useMonitoring(Serial);
  motor.init();
  motor.initFOC();
  motor.target = 0;
  command.add('M', doMotor, "motor");
  command.add('F', doFFVelocity, "feed forward velocity");
  command.add('U', doFFVoltageQ, "feed forward voltage q");
  command.add('D', doFFCurrentD, "feed forward current d");
  Serial.println(F("Motor ready."));
  _delay(1000);
}

void loop() {
  motor.loopFOC();
  motor.move();
  command.run();
}
