// Sensorless Commander sketch: the library example motor_commands_serial_examples full_control_serial with the
// MXLEMMING flux observer of Arduino-FOC-drivers (src/encoders/MXLEMMING_observer) as the sensor. The observer needs
// phase currents and the motor values, so the hardware is the hub motor of the edge-case sketch (15 pole pairs,
// 0.155 Ohm, KV 17.17, 0.4 mH, 26 V) with inline current sense, foc_current torque control. Changes from the
// library example:
//   - BLDCMotor(15, 0.155, 17.17, 0.0004) and MXLEMMINGObserverSensor sensor(motor), no sensor pins
//   - InlineCurrentSense(100 mV/A, A0, A2), foc_current, current limit 2 A
//   - no sensor alignment (sensor_direction CW, zero_electric_angle 0, as the observer README says); current sense
//     alignment at 0.8 V
//   - starts in velocity_openloop at target 0: the observer has no flux at standstill; a scenario spins the motor
//     open loop, then switches to closed loop (AC1)
//   - velocity PI 0.4 / 1 (hub motor values of the edge-case sketch)
#include <SimpleFOC.h>
#include <encoders/MXLEMMING_observer/MXLEMMINGObserverSensor.h>

// BLDC motor & driver instance
BLDCMotor motor = BLDCMotor(15, 0.155f, 17.17f, 0.0004f);
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);
// 100 mV/A: +-25 A on the 5 V simulated ADC (12 bits by default)
InlineCurrentSense current_sense = InlineCurrentSense(100.0f, A0, A2);

// flux observer instance
MXLEMMINGObserverSensor sensor = MXLEMMINGObserverSensor(motor);


// commander interface
Commander command = Commander(Serial);
void onMotor(char* cmd){ command.motor(&motor, cmd); }


void setup() {

  // use monitoring with serial
  Serial.begin(115200);
  // enable more verbose output for debugging
  // comment out if not needed
  SimpleFOCDebug::enable(&Serial);

  // initialize the observer and link the motor to it
  sensor.init();
  motor.linkSensor(&sensor);

  // driver config
  // power supply voltage [V]
  driver.voltage_power_supply = 26;
  driver.init();
  // link driver
  motor.linkDriver(&driver);
  current_sense.linkDriver(&driver);
  current_sense.init();
  motor.linkCurrentSense(&current_sense);

  // current sense alignment voltage: ~5 A in the 0.155 Ohm phases (the default 3 V would be ~19 A)
  motor.voltage_sensor_align = 0.8f;
  // no sensor alignment with the observer
  motor.sensor_direction = Direction::CW;
  motor.zero_electric_angle = 0;

  // choose FOC modulation
  motor.foc_modulation = FOCModulationType::SpaceVectorPWM;
  motor.torque_controller = TorqueControlType::foc_current;
  // set control loop type to be used
  motor.controller = MotionControlType::velocity_openloop;
  // contoller configuration based on the controll type
  motor.PID_velocity.P = 0.4f;
  motor.PID_velocity.I = 1;
  motor.PID_velocity.D = 0;
  motor.current_limit = 2;
  motor.voltage_limit = 4;

  // velocity low pass filtering time constant
  motor.LPF_velocity.Tf = 0.01f;

  // angle loop controller
  motor.P_angle.P = 20;
  // angle loop velocity limit
  motor.velocity_limit = 50;

  // comment out if not needed
  motor.useMonitoring(Serial);

  // initialise motor
  motor.init();
  // start FOC (current sense alignment only)
  motor.initFOC();

  // set the inital target value
  motor.target = 0;

  // define the motor id
  command.add('A', onMotor, "motor");

  Serial.println(F("Motor commands sketch | Initial motion control > velocity open loop : target 0."));

  _delay(1000);
}


void loop() {
  // iterative setting FOC phase voltage
  motor.loopFOC();

  // iterative function setting the outter loop target
  motor.move();

  // user communication
  command.run();
}
