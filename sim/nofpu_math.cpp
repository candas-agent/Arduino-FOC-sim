// The mathematical functions of the simulator when the library is compiled without FPU (--build stm32-nofpu, suite/build.py):
// the ones of that compiler calculate without FPU too, many times slower. These are those of the ARM compiler with FPU
// (named fpu_... by build.py), which take their arguments in the registers of the FPU. Same results.
#define FPU_CALL __attribute__((pcs("aapcs-vfp")))
#define ONE(f) extern "C" FPU_CALL double fpu_##f(double); extern "C" double f(double x) { return fpu_##f(x); }
#define TWO(f) extern "C" FPU_CALL double fpu_##f(double, double); extern "C" double f(double x, double y) { return fpu_##f(x, y); }
ONE(sin) ONE(cos) ONE(exp) ONE(log) ONE(floor) ONE(round) ONE(sqrt) TWO(pow) TWO(fmod)
extern "C" FPU_CALL void fpu_sincos(double, double*, double*);   // the compiler puts it in place of a sin() and a cos()
extern "C" void sincos(double x, double* s, double* c) { fpu_sincos(x, s, c); }
