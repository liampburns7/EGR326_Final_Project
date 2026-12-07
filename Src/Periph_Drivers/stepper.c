#include "stepper.h"

static const uint8_t wave_seq[4] = {
    0x01, // 0001
    0x02, // 0010
    0x04, // 0100
    0x08, // 1000
};

static const uint8_t fullstep_seq[4] = {
    0x03, // 0011
    0x06, // 0110
    0x0C, // 1100
    0x09, // 1001
};

static uint8_t current_phase = 0;
static volatile bool step_mode; // Global variable to track stepping mode
static volatile uint32_t steps_remaining = 0;
static volatile int8_t move_direction = STEPPER_CW;
static volatile bool move_fullstep = false;
static volatile bool continuous_mode = false;
static volatile int32_t stepper_position = 0;

void Stepper_Init(void) {
    RCC->AHB1ENR |= 1 | 2 | 4 | 8;

    /* Clear pin modes */
    IN1_PORT->MODER &= ~(3U << (IN1_PIN * 2));
    IN2_PORT->MODER &= ~(3U << (IN2_PIN * 2));
    IN3_PORT->MODER &= ~(3U << (IN3_PIN * 2));
    IN4_PORT->MODER &= ~(3U << (IN4_PIN * 2));

    /* Set pin modes to output */
    IN1_PORT->MODER |= (1U << (IN1_PIN * 2));
    IN2_PORT->MODER |= (1U << (IN2_PIN * 2));
    IN3_PORT->MODER |= (1U << (IN3_PIN * 2));
    IN4_PORT->MODER |= (1U << (IN4_PIN * 2));

    /* Initialize timer for nonblocking functionality */
    RCC->APB1ENR |= 0x20U; // Enable TIM7 clock
    TIM7->CR1 = 0;
    TIM7->PSC = 16000 - 1; // 1KHz timer frequency (assuming 16 MHz clock)
    TIM7->ARR = 10 - 1; // Auto-reload value for 10ms
    TIM7->CNT = 0; // Reset counter

    TIM7->SR = 0;  // Clear pending flags
    TIM7->DIER |= 1;

    NVIC_EnableIRQ(TIM7_IRQn);
}

void Stepper_Write(uint8_t pattern) {
    IN1_PORT->ODR = (IN1_PORT->ODR & ~(1U << IN1_PIN)) | ((pattern & 0x01) << IN1_PIN);
    IN2_PORT->ODR = (IN2_PORT->ODR & ~(1U << IN2_PIN)) | (((pattern >> 1) & 0x01) << IN2_PIN);
    IN3_PORT->ODR = (IN3_PORT->ODR & ~(1U << IN3_PIN)) | (((pattern >> 2) & 0x01) << IN3_PIN);
    IN4_PORT->ODR = (IN4_PORT->ODR & ~(1U << IN4_PIN)) | (((pattern >> 3) & 0x01) << IN4_PIN);
}

void Stepper_Step(int8_t direction, bool fullstep) {
    if (direction == STEPPER_CW) {
        current_phase = (current_phase + 1) % 4;
        stepper_position++;
    } else if (direction == STEPPER_CCW) {
        current_phase = (current_phase + 3) % 4; // equivalent to (current_phase - 1 + 4) % 4
        stepper_position--;
    } else {
        // Invalid direction, do nothing
        return;
    }

    Stepper_Write(fullstep ? fullstep_seq[current_phase] : wave_seq[current_phase]);
}

void Stepper_Move(int32_t steps, bool fullstep)
{
    // Ignore zero-step requests
    if (steps == 0)
        return;

    // Temporarily disable timer interrupt
    NVIC_DisableIRQ(TIM7_IRQn);
    TIM7->CR1 &= ~(1); // Disable TIM7

    // Configure movement (typecasting steps prevents edge case overflow)
    move_direction = (steps > 0) ? STEPPER_CW : STEPPER_CCW;
    steps_remaining = (steps < 0) ? (uint32_t)(-(int64_t)steps) : (uint32_t)steps;

    move_fullstep = fullstep;
    continuous_mode = false;

    // Reset timer
    TIM7->CNT = 0;
    TIM7->SR = 0;
    NVIC_ClearPendingIRQ(TIM7_IRQn);

    // Start movement
    NVIC_EnableIRQ(TIM7_IRQn);
    TIM7->CR1 |= TIM_CR1_CEN;
}

void Stepper_SetSpeed(uint16_t delay_ms)
{
    if (delay_ms == 0 || delay_ms > 6553)
        return;

    TIM7->ARR = delay_ms - 1U;
    TIM7->CNT = 0;
}

void Stepper_Start(bool fullstep)
{
    TIM7->CR1 &= ~TIM_CR1_CEN;

    steps_remaining = 0;
    continuous_mode = true;
    step_mode = fullstep;

    TIM7->CNT = 0;
    TIM7->SR = 0;

    TIM7->CR1 |= TIM_CR1_CEN;
}

void Stepper_Stop(void)
{
    TIM7->CR1 &= ~1; // Disable TIM7

    Stepper_Release();
}

void Stepper_Rotate(float degrees, bool fullstep) {
    int32_t steps = (int32_t)(degrees / 0.18); // Convert degrees to steps (assuming 0.18 degrees per step)
    Stepper_Move(steps, fullstep);
}

void Stepper_Release(void) {
    Stepper_Write(0x00); // De-energize all coils
}

void TIM7_IRQHandler(void)
{
    if (TIM7->SR & 1) {     // Check if update interrupt flag is set

        // Clear update interrupt flag
        TIM7->SR &= ~(1);

        // Continuous rotation
        if (continuous_mode) {
            Stepper_Step(STEPPER_CW, step_mode);
        }

        // Finite movement
        else if (steps_remaining > 0) {

            // Execute one step
            Stepper_Step(move_direction, move_fullstep);

            // Decrement remaining steps
            steps_remaining--;

            // Stop timer when movement completes
            if (steps_remaining == 0) {
                TIM7->CR1 &= ~TIM_CR1_CEN;
            }
        }

        if (steps_remaining == 0 && !continuous_mode) {
            Stepper_Release(); // De-energize coils when done
        }
    }
}


//Added by Matt to track stepper position
void Stepper_SetHome(void)
{
    stepper_position = 0;
}

int32_t Stepper_GetPosition(void)
{
    return stepper_position;
}

void Stepper_SetPosition(int32_t position)
{
    stepper_position = position;
}