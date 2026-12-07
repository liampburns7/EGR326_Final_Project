/*
* File: ultrasonic.c
*
* Description: Driver for the HC-SR04 ultrasonic distance sensor
*   using TIM2 PWM output and input capture.
*
* Pin Configuration:
*   PB2  - TIM2_CH4 (TRIG)
*   PB10 - TIM2_CH3 (ECHO)
*
*/

/******************** INCLUDES ********************/

#include "stm32f446xx.h"
#include "ultrasonic.h"

/******************** DEFINES ********************/

#define TIM2_FCLK       30000000U
#define TIM2_FREQ       1000000U
#define TIM2_PERIOD_US  60000U
#define TRIG_PULSE_US   10U
#define OUTLIER_DELTA_CM 50.0f
#define STEP_CONFIRM_SAMPLES 10

/******************** PRIVATE VARIABLES ********************/

typedef enum {
    WAIT_RISING,
    WAIT_FALLING
} ECHO_STATE;

static ECHO_STATE echo_state = WAIT_RISING;

static uint16_t rising_capture = 0;
static uint16_t falling_capture = 0;
static float average_cm = 0.0f;
static float candidate_cm = 0.0f;
static uint8_t candidate_count = 0;

/******************** PRIVATE FUNCTION PROTOTYPES ********************/

static void init_gpio(void);
static void init_tmr2(void);

static float calculate_distance(uint16_t rise_capt,
                                uint16_t fall_capt);
static void filter_distance(float sample_cm);

/******************** PUBLIC FUNCTIONS ********************/

void Ultrasonic_Init(void) {
    echo_state = WAIT_RISING;
    rising_capture = 0;
    falling_capture = 0;
    average_cm = 0.0f;
    candidate_cm = 0.0f;
    candidate_count = 0;

    init_gpio();
    init_tmr2();
}

void Ultrasonic_Update(void) {

    // Check for an echo edge
    if (TIM2->SR & (1U << 3U)) {

        switch (echo_state) {

            case WAIT_RISING:
                // Store rising edge capture value
                rising_capture = TIM2->CCR3;

                // Configure CH3 for falling edge capture
                TIM2->CCER &= ~(1U << 8U);
                TIM2->CCER |=  (1U << 9U);
                TIM2->CCER |=  (1U << 8U);

                echo_state = WAIT_FALLING;
                break;

            case WAIT_FALLING:
                // Store falling edge capture value
                falling_capture = TIM2->CCR3;

                // Configure CH3 for rising edge capture
                TIM2->CCER &= ~(1U << 8U);
                TIM2->CCER &= ~(1U << 9U);
                TIM2->CCER |=  (1U << 8U);

                filter_distance(calculate_distance(rising_capture, falling_capture));

                echo_state = WAIT_RISING;
                break;

            default:
                TIM2->SR = ~(1U << 3U); // Clear flag
                echo_state = WAIT_RISING;
                break;
        }
    }
}

float Ultrasonic_GetDistance(void) {
    return average_cm;
}

/******************** PRIVATE FUNCTIONS ********************/

static void init_gpio(void) {
    /*
    * PB2  - Alternate Function 1 (TIM2_CH4)
    * PB10 - Alternate Function 1 (TIM2_CH3), Pull-down
    */

    RCC->AHB1ENR |= 0x2U;  // Enable GPIOB clock

    // Configure GPIO modes
    GPIOB->MODER &= ~(0b11U << (2U * 2U));
    GPIOB->MODER &= ~(0b11U << (10U * 2U));
    GPIOB->MODER |=  (0b10U << (2U * 2U));
    GPIOB->MODER |=  (0b10U << (10U * 2U));

    // Configure PB10 pull-down
    GPIOB->PUPDR &= ~(0b11U << (10U * 2U));
    GPIOB->PUPDR |=  (0b10U << (10U * 2U));

    // Clear alternate function registers
    GPIOB->AFR[0] &= ~(0b1111U << (2U * 4U));
    GPIOB->AFR[1] &= ~(0b1111U << ((10U - 8U) * 4U));

    // Configure AF1 for both pins
    GPIOB->AFR[0] |= (0b0001U << (2U * 4U));
    GPIOB->AFR[1] |= (0b0001U << ((10U - 8U) * 4U));

    GPIOB->BSRR = (1U << (2U + 16U));
}

static void init_tmr2(void) {
    /*
    * TIM2 Configuration:
    *   Counter Frequency: 1 MHz
    *   Counter Period:    60 ms
    *   CH4: PWM output (TRIG)
    *   CH3: Input capture (ECHO)
    */

    uint16_t psc_val = (TIM2_FCLK / TIM2_FREQ) - 1U;
    uint16_t arr_val = TIM2_PERIOD_US - 1U;

    RCC->APB1ENR |= 0x1U;  // Enable TIM2 clock
    TIM2->CR1 &= ~(1U);    // Stop timer

    /***** Configure Timer Base *****/

    TIM2->PSC = psc_val;
    TIM2->ARR = arr_val;
    TIM2->CNT = 0;

    /***** Clear CH3 and CH4 Configuration *****/

    TIM2->CCER &= ~((1U << 8U) | (1U << 12U));
    TIM2->CCMR2 &= ~(0xFFFFU);

    /***** CH4 Configuration (TRIG) *****/

    TIM2->CCMR2 |= (0b110U << (4U + 8U));
    TIM2->CCR4 = TRIG_PULSE_US;

    TIM2->CCER &= ~((1U << 13U) | (1U << 15U));
    TIM2->CCER |= (1U << 12U);

    /***** CH3 Configuration (ECHO) *****/

    TIM2->CCMR2 |= 1U;
    TIM2->CCER &= ~((1U << 9U) | (1U << 11U));
    TIM2->CCER |= (1U << 8U);

    /***** Start Timer *****/

    TIM2->EGR = 1U;  // Load prescaler immediately
    TIM2->SR = 0;    // Clear pending flags
    TIM2->CR1 = 1U;
}

static float calculate_distance(uint16_t rise_capt,
                                uint16_t fall_capt) {

    uint16_t delta_t_us;

    // Calculate time between rising and falling edges
    if (fall_capt >= rise_capt) {
        delta_t_us = fall_capt - rise_capt;
    } else {
        // Account for timer rollover mid-echo
        delta_t_us = (TIM2_PERIOD_US - rise_capt) + fall_capt;
    }

    // Convert echo pulse width to centimeters.
    return (float)delta_t_us / 58.0f;
}

static void filter_distance(float sample_cm)
{
    if (sample_cm <= 0.0f) {
        candidate_count = 0;
        return;
    }

    float delta = sample_cm - average_cm;
    if (average_cm == 0.0f) {
        average_cm = sample_cm;
    } else if (delta >= -OUTLIER_DELTA_CM && delta <= OUTLIER_DELTA_CM) {
        average_cm += 0.25f * delta;
    } else {
        // Require several readings near the same new distance before switching.
        float candidate_delta = sample_cm - candidate_cm;
        if (candidate_count == 0 ||
            candidate_delta < -OUTLIER_DELTA_CM ||
            candidate_delta > OUTLIER_DELTA_CM) {
            candidate_cm = sample_cm;
            candidate_count = 1;
            return;
        }

        if (++candidate_count < STEP_CONFIRM_SAMPLES) {
            return;
        }
        average_cm = sample_cm;
    }

    candidate_count = 0;
}
