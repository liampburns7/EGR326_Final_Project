#include "systick.h"

static volatile uint32_t system_ms = 0;

void SysTick_Handler(void)
{
    system_ms++;
}

void Timebase_Init(void)
{
    // Generate an interrupt every 1 ms
    SysTick_Config(SystemCoreClock / 1000U);
}

uint32_t millis(void)
{
    return system_ms;
}

void systick_delayMS(uint32_t ms)
{
    uint32_t start = millis();

    while ((uint32_t)(millis() - start) < ms);
}