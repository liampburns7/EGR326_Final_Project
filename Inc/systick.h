#ifndef __SYSTICK__
#define __SYSTICK__

#include "stm32f446xx.h"

void SysTick_Handler(void);
void Timebase_Init(void);
uint32_t millis(void);

#endif