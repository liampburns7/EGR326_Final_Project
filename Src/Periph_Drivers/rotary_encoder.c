#include "rotary_encoder.h"

uint8_t current_state, previous_state;
volatile int32_t encoder_position = 0; // Global variable to track the encoder position
volatile int32_t last_encoder_position = 0; // Store the previous encoder position

void init_encoder(void) {
  /* Encoder Initialization 
  *  
  * Configures the GPIO pins and EXTI channels for
  * use with encoder.
  * 
  * Pinout:
  * - PC7: Rotary Encoder A
  * - PC8: Rotary Encoder B
  */

  RCC->AHB1ENR |= (1 << (
        ENCODER_GPIO_PORT == GPIOA ? 0 : 
        ENCODER_GPIO_PORT == GPIOB ? 1 : 
        ENCODER_GPIO_PORT == GPIOC ? 2 :
        ENCODER_GPIO_PORT == GPIOD ? 3 : 0)); 

  /****** Rotary Encoder ******/

  /* Set pins to input mode */
  ENCODER_GPIO_PORT->MODER &= ~(0x3 << (ENCODER_PIN_A * 2));
  ENCODER_GPIO_PORT->MODER &= ~(0x3 << (ENCODER_PIN_B * 2));

  /* Set pull-ups */
  ENCODER_GPIO_PORT->PUPDR &= ~(0x3 << (ENCODER_PIN_A * 2));
  ENCODER_GPIO_PORT->PUPDR &= ~(0x3 << (ENCODER_PIN_B * 2));
  ENCODER_GPIO_PORT->PUPDR |= (0x1 << (ENCODER_PIN_A * 2));
  ENCODER_GPIO_PORT->PUPDR |= (0x1 << (ENCODER_PIN_B * 2));

  /* Enable SYSCFG clock */
  RCC->APB2ENR |= 0x4000;

//NOTE: EXTI block was modified to reflect schematic pinout of PC7 and PC8
/* Route EXTI7 and EXTI8 to GPIOC */

// EXTI7 (PC7)
SYSCFG->EXTICR[1] &= ~(0xFU << 12);
SYSCFG->EXTICR[1] |=  (0x2U << 12);

// EXTI8 (PC8)
SYSCFG->EXTICR[2] &= ~(0xFU << 0);
SYSCFG->EXTICR[2] |=  (0x2U << 0);

/* Unmask EXTI7 and EXTI8 */
EXTI->IMR |= (1U << 7) | (1U << 8);

/* Enable rising and falling edge detection */
EXTI->RTSR |= (1U << 7) | (1U << 8);
EXTI->FTSR |= (1U << 7) | (1U << 8);

/* Clear pending flags */
EXTI->PR = (1U << 7) | (1U << 8);


  /* Enable shared EXTI5-9 interrupt in NVIC */
  NVIC_EnableIRQ(EXTI9_5_IRQn);

  /* Establish the initial encoder state */
  update_encoder();
  previous_state = current_state;
}


void update_encoder(void) {
  /* Update Encoder
  *
  * Updates single-bit global state variables for 
  * encoder A and B pins.
  * 
  * Should be run on every single edge detection.
  * 
  */

  previous_state = current_state;

  uint8_t A = (ENCODER_GPIO_PORT->IDR >> ENCODER_PIN_A) & 0x1U;
  uint8_t B = (ENCODER_GPIO_PORT->IDR >> ENCODER_PIN_B) & 0x1U;

  current_state = (A << 1) | B;
}

int8_t get_encoder_transition(void) {
  /* Get Encoder Transitions
  *
  * Decodes the raw state transitions of rotary encoder based
  * on gray code. Ignores invalid state transitions.
  * 
  * Returns 1 for CW, -1 for CW, 0 for invalid state.
  * 
  */

  // Clockwise: 
  // 00 -> 01, 01 -> 11, 11 -> 10, 10 -> 00

  if (previous_state == 0b00 && current_state == 0b01) return 1;
  if (previous_state == 0b01 && current_state == 0b11) return 1;
  if (previous_state == 0b11 && current_state == 0b10) return 1;
  if (previous_state == 0b10 && current_state == 0b00) return 1;

  // Counter Clockwise: 
  // 00 -> 10, 10 -> 11, 11 -> 01, 01 -> 00

  if (previous_state == 0b00 && current_state == 0b10) return -1;
  if (previous_state == 0b10 && current_state == 0b11) return -1;
  if (previous_state == 0b11 && current_state == 0b01) return -1;
  if (previous_state == 0b01 && current_state == 0b00) return -1;

  return 0;
}

int8_t get_encoder_step(void) {
  /* Get Encoder Step
  * 
  * Requires four state transitions in order
  * to classify a single encoder step. 
  * 
  * Returns 1 for CW, -1 for CCW, and 0 for no change.
  * 
  */

  static int8_t accumulator = 0;

  // Increment accumulator by 1 (CW) or -1 (CCW)
  accumulator += get_encoder_transition();

  if (accumulator >= 4) { // Four CW transitions
    accumulator = 0;      // Reset accumulator
    return 1;             // Positive for CW
  }

  if (accumulator <= -4) {  // Four CCW transitions
    accumulator = 0;        // Reset accumulator
    return -1;              // Negative for CCW
  }

  return 0;
}