// How a sketch wires the simulated motor and its sensors to the pins of a simulated microcontroller (stm32/board, esp32).
#pragma once
// The simulated motor on the pins (stm32/board/motor_link.h, esp32/motor_link.h); Arduino pin numbers, -1: not wired
struct SimMotorPins {
  int pwm[3], en[3];    // outputs of a timer, enable pin of each leg
  int cs[3];            // current sensors
  bool low_side;        // under the low sides, else in line with the phases
  int in[7];            // hall A, B, C, encoder A, B, index, PWM output of a magnetic sensor
  int spi_cs;           // AS5047 on SPI1
  int pwm_low[3] = {-1, -1, -1};  // 6PWM: the low sides, pwm being the high ones, without enable pins; -1: the driver chip makes them
  double opamp = 0;     // STM32G4: the sensors are on inputs of op-amps of the processor, behind resistors that divide by this; 0: on the ADC
  // stepper on two H-bridges, in place of pwm; en: one for each coil. dir[0] < 0: 4PWM, coil[]: the inputs 1A, 1B, 2A, 2B of the legs;
  // else 2PWM: coil[0], coil[1] the PWM of each bridge, dir[] its two direction inputs (coil A, then coil B)
  int coil[4] = {-1, -1, -1, -1}, dir[4] = {-1, -1, -1, -1};
  bool i2c = false;     // the magnetic sensor is on an I2C bus
  int analog = -1;      // analog output of the magnetic sensor
};
void simConnectMotor(const SimMotorPins& pins);  // to call first in setup()
