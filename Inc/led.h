#ifndef LED_H
#define LED_H

#include "stm32f446xx.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LED_ON        255U
#define LED_OFF       0U
#define ON_THRESHOLD  128U

/**
 * @brief Hardware mapping for one PWM output.
 * @note The caller must use a valid GPIO pin / timer / channel / AF mapping.
 */
typedef struct {
    TIM_TypeDef *timer;
    uint8_t channel;             // 1..4
    uint8_t af;                  // Alternate-function number (0..15)
} LED_PWMConfig_t;

/**
 * @brief One LED, controlled by GPIO or timer PWM.
 *        timer == NULL means ordinary GPIO output.
 */
typedef struct {
    GPIO_TypeDef *port;
    uint8_t pin;                 // 0..15
    uint8_t state;               // Last commanded brightness (0..255)
    TIM_TypeDef *timer;          // NULL for GPIO LEDs
    uint8_t channel;             // 1..4 for PWM LEDs
} LED_t;

/**
 * @brief Initialize an active-high LED.
 * @param pwm NULL for GPIO output, or a pointer to its PWM mapping.
 * @note For PWM, call LED_PWM_TimerInit() first.
 * @return true on success; false on invalid arguments.
 */
bool LED_init(LED_t *led, GPIO_TypeDef *port,
              uint8_t pin, const LED_PWMConfig_t *pwm);

/**
 * @brief Set up one dedicated timer for PWM output on channels 1..4.
 * @param timer One of TIM2, TIM3, TIM4, or TIM5.
 * @param timer_clk_hz Actual timer input clock (not necessarily CPU clock).
 * @param pwm_freq_hz PWM frequency in Hz.
 * @return true if the 1-MHz-counter configuration is representable.
 * @warning Resets the timer, including all of its PWM channels. Call once
 *          before initializing LEDs that share the timer.
 */
bool LED_PWM_TimerInit(TIM_TypeDef *timer,
                       uint32_t timer_clk_hz,
                       uint32_t pwm_freq_hz);

/**
 * @brief Set brightness from 0 (off) through 255 (fully on).
 *        GPIO LEDs use ON_THRESHOLD to choose on/off.
 */
void LED_set(LED_t *led, uint8_t state);

#endif // LED_H
