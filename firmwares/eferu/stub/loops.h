// Included before main.c and util.c: the firmware waits in loops that only an interrupt ends, so every turn of a
// while loop lets the simulated time advance by one control period (the interrupt runs there).
#include "stm32f1xx_hal.h"
#include <stdlib.h>
#define while(x) while ((x) && sim_idle())
