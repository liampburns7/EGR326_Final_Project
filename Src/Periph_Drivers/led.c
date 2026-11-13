#include "led.h"

#define LED_PWM_COUNTER_HZ 1000000U

/* Enable the clock for a GPIO port supported by this device. */
static bool LED_EnableGPIOClock(GPIO_TypeDef *port)
{
    uint32_t enable_bit;

    if      (port == GPIOA) enable_bit = RCC_AHB1ENR_GPIOAEN;
    else if (port == GPIOB) enable_bit = RCC_AHB1ENR_GPIOBEN;
    else if (port == GPIOC) enable_bit = RCC_AHB1ENR_GPIOCEN;
    else if (port == GPIOD) enable_bit = RCC_AHB1ENR_GPIODEN;
    else if (port == GPIOE) enable_bit = RCC_AHB1ENR_GPIOEEN;
    else if (port == GPIOH) enable_bit = RCC_AHB1ENR_GPIOHEN;
    else return false;

    RCC->AHB1ENR |= enable_bit;
    (void)RCC->AHB1ENR;         // Allow peripheral clock to become active
    return true;
}

/* Write the duty-cycle comparison value for the selected channel. */
static void LED_WriteCCR(TIM_TypeDef *timer, uint8_t channel, uint32_t compare)
{
    switch (channel) {
        case 1: timer->CCR1 = compare; break;
        case 2: timer->CCR2 = compare; break;
        case 3: timer->CCR3 = compare; break;
        case 4: timer->CCR4 = compare; break;
        default: break;
    }
}

bool LED_PWM_TimerInit(TIM_TypeDef *timer,
                       uint32_t timer_clk_hz,
                       uint32_t pwm_freq_hz)
{
    if (pwm_freq_hz == 0U ||
        timer_clk_hz < LED_PWM_COUNTER_HZ ||
        (timer_clk_hz % LED_PWM_COUNTER_HZ) != 0U ||
        (LED_PWM_COUNTER_HZ % pwm_freq_hz) != 0U) {
        return false;
    }

    const uint32_t period = LED_PWM_COUNTER_HZ / pwm_freq_hz;
    if (period < 2U) {
        return false;
    }

    uint32_t timer_enable_bit;
    if      (timer == TIM2) timer_enable_bit = RCC_APB1ENR_TIM2EN;
    else if (timer == TIM3) timer_enable_bit = RCC_APB1ENR_TIM3EN;
    else if (timer == TIM4) timer_enable_bit = RCC_APB1ENR_TIM4EN;
    else if (timer == TIM5) timer_enable_bit = RCC_APB1ENR_TIM5EN;
    else return false;

    // TIM3 and TIM4 have 16-bit ARR; TIM2 and TIM5 have 32-bit ARR.
    if ((timer == TIM3 || timer == TIM4) && period > 65536U) {
        return false;
    }

    RCC->APB1ENR |= timer_enable_bit;
    (void)RCC->APB1ENR;

    // This function takes exclusive ownership of the timer.
    timer->CR1   = 0U;          // Disable timer while configuring
    timer->CR2   = 0U;
    timer->SMCR  = 0U;
    timer->DIER  = 0U;
    timer->CCER  = 0U;          // Disable all four output channels
    timer->CCMR1 = 0U;
    timer->CCMR2 = 0U;
    timer->CCR1  = 0U;
    timer->CCR2  = 0U;
    timer->CCR3  = 0U;
    timer->CCR4  = 0U;

    timer->PSC = (timer_clk_hz / LED_PWM_COUNTER_HZ) - 1U;
    timer->ARR = period - 1U;
    timer->CNT = 0U;

    timer->CR1 = TIM_CR1_ARPE;  // ARR preload, edge-aligned up-counting
    timer->EGR = TIM_EGR_UG;    // Load PSC/ARR and reset prescaler counter
    timer->SR  = 0U;
    timer->CR1 |= TIM_CR1_CEN; // Start timer

    return true;
}

bool LED_init(LED_t *led, GPIO_TypeDef *port,
              uint8_t pin, const LED_PWMConfig_t *pwm)
{
    if (led == NULL || port == NULL || pin > 15U) {
        return false;
    }

    if (pwm != NULL) {
        if (pwm->timer == NULL || pwm->channel < 1U ||
            pwm->channel > 4U || pwm->af > 15U) {
            return false;
        }
        if (pwm->timer != TIM2 && pwm->timer != TIM3 &&
            pwm->timer != TIM4 && pwm->timer != TIM5) {
            return false;
        }
    }

    if (!LED_EnableGPIOClock(port)) {
        return false;
    }

    *led = (LED_t){0};
    led->port = port;
    led->pin  = pin;
    led->state = LED_OFF;

    const uint32_t mode_shift = 2U * pin;
    port->MODER  &= ~(3U << mode_shift);
    port->OTYPER &= ~(1U << pin);        // Push-pull
    port->PUPDR  &= ~(3U << mode_shift); // No pull-up/down

    if (pwm == NULL) {
        // Drive LOW before changing to regular GPIO output mode.
        port->BSRR = 1U << (pin + 16U);
        port->MODER |= 1U << mode_shift;
        return true;
    }

    led->timer   = pwm->timer;
    led->channel = pwm->channel;

    // Configure AF0..AF15 in AFR[0] (pins 0..7) or AFR[1] (8..15).
    const uint32_t afr_index = pin / 8U;
    const uint32_t afr_shift = 4U * (pin % 8U);
    port->AFR[afr_index] &= ~(0xFU << afr_shift);
    port->AFR[afr_index] |= ((uint32_t)pwm->af << afr_shift);

    // Channels 1/2 occupy CCMR1; channels 3/4 occupy CCMR2.
    volatile uint32_t *ccmr = (pwm->channel <= 2U) ?
        &pwm->timer->CCMR1 : &pwm->timer->CCMR2;
    const uint32_t ccmr_shift = ((pwm->channel - 1U) % 2U) * 8U;
    const uint32_t ccer_shift = (pwm->channel - 1U) * 4U;

    // Disable this channel; preserve other channel settings.
    pwm->timer->CCER &= ~(0xFU << ccer_shift);
    *ccmr &= ~(0xFFU << ccmr_shift);

    // CCxS = 00 (output), OCxM = 110 (PWM mode 1), OCxPE = 1.
    *ccmr |= (6U << (ccmr_shift + 4U));
    *ccmr |= (1U << (ccmr_shift + 3U));
    LED_WriteCCR(pwm->timer, pwm->channel, 0U);

    // CCxE=1, CCxP=0: enable non-inverted PWM output.
    pwm->timer->CCER |= 1U << ccer_shift;
    port->MODER |= 2U << mode_shift;    // Alternate-function GPIO mode

    return true;
}

void LED_set(LED_t *led, uint8_t state)
{
    if (led == NULL || led->port == NULL) {
        return;
    }

    led->state = state;

    if (led->timer != NULL) {
        // PWM: scale 0..255 to 0..ARR+1 (including true 100% duty).
        const uint32_t period = led->timer->ARR + 1U;
        const uint32_t compare = (uint32_t)(
            ((uint64_t)period * state + 127U) / 255U
        );
        LED_WriteCCR(led->timer, led->channel, compare);
    } else {
        // Ordinary GPIO: threshold brightness into OFF or ON.
        led->port->BSRR = (state >= ON_THRESHOLD) ?
            (1U << led->pin) : (1U << (led->pin + 16U));
    }
}
