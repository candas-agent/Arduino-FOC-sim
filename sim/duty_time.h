#pragma once
// time that the board needs to compute the new duty cycles (linker option --wrap, suite/build.py): the simulated microcontrollers only
// count the time of the accesses to their registers. Part of the file that includes it, which gives g_linked and calculated()
extern "C" void __real__Z19_writeDutyCycle3PWMfffPv(float a, float b, float c, void* params);
extern "C" void __wrap__Z19_writeDutyCycle3PWMfffPv(float a, float b, float c, void* params) {
  if (g_linked) calculated(a, b, c);
  __real__Z19_writeDutyCycle3PWMfffPv(a, b, c, params);
}
extern "C" void __real__Z19_writeDutyCycle6PWMfffP10PhaseStatePv(float a, float b, float c, void* states, void* params);
extern "C" void __wrap__Z19_writeDutyCycle6PWMfffP10PhaseStatePv(float a, float b, float c, void* states, void* params) {
  if (g_linked) calculated(a, b, c);
  __real__Z19_writeDutyCycle6PWMfffP10PhaseStatePv(a, b, c, states, params);
}
extern "C" void __real__Z19_writeDutyCycle2PWMffPv(float a, float b, void* params);
extern "C" void __wrap__Z19_writeDutyCycle2PWMffPv(float a, float b, void* params) {
  if (g_linked) calculated(a, b, 0);
  __real__Z19_writeDutyCycle2PWMffPv(a, b, params);
}
extern "C" void __real__Z19_writeDutyCycle4PWMffffPv(float a1, float b1, float a2, float b2, void* params);
extern "C" void __wrap__Z19_writeDutyCycle4PWMffffPv(float a1, float b1, float a2, float b2, void* params) {
  if (g_linked) calculated(a1 + b1, a2 + b2, 0);
  __real__Z19_writeDutyCycle4PWMffffPv(a1, b1, a2, b2, params);
}
