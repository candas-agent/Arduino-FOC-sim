// The name that the tests write for the processors of a family other than its first one, and the highest clock of their ADC [MHz] in
// their datasheets. To include after BOARD is defined from the family.
#if defined(STM32F103xB) && !defined(GD32F1x0)  // medium density: TIM1 to TIM4, two ADCs, no PC0 to PC5 on the 48-pin package
#undef BOARD
#define BOARD "F103C8"
#elif defined(STM32F405xx)
#undef BOARD
#define BOARD "F405"
#elif defined(STM32F411xE)  // one ADC, no TIM8
#undef BOARD
#define BOARD "F411"
#elif defined(STM32G474xx)  // five ADCs, TIM20
#undef BOARD
#define BOARD "G474"
#elif defined(STM32F3xx)  // four ADCs, TIM20
#undef BOARD
#define BOARD "F303"
#endif
