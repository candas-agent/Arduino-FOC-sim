// Added by suite/esp32core.py to the functions of Espressif that read and write the registers of the PWM peripherals: the registers
// say what is true now when the function starts, and the simulated microcontroller takes what it wrote when it ends.
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
void simRegistersBefore(volatile void* dev);
void simRegistersAfter(volatile void* dev);
#ifdef __cplusplus
}
#endif
static inline __attribute__((unused)) void simRegistersDone(volatile void** dev) { simRegistersAfter(*dev); }
#define SIM_REGISTERS(dev) __attribute__((cleanup(simRegistersDone))) volatile void* sim_dev_ = (dev); simRegistersBefore(sim_dev_)
