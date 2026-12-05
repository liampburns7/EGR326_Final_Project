#include "keypad.h"

typedef struct {
    GPIO_TypeDef *port;
    uint8_t pin;
} KeypadPin_t;

static const KeypadPin_t rows[4] = {
    {KPD_R0_PORT, KPD_R0_PIN},
    {KPD_R1_PORT, KPD_R1_PIN},
    {KPD_R2_PORT, KPD_R2_PIN},
    {KPD_R3_PORT, KPD_R3_PIN}
};

static const KeypadPin_t cols[3] = {
    {KPD_C0_PORT, KPD_C0_PIN},
    {KPD_C1_PORT, KPD_C1_PIN},
    {KPD_C2_PORT, KPD_C2_PIN}
};

void Keypad_Init(void) 
{
  /* Keypad Initialization 
  *  
  * Configures GPIO for keypad use
  * 
  */
  RCC->AHB1ENR |= 1 | 2 | 4 | 8;        // GPIO clock enable

  for (uint8_t i = 0; i < 4; i++) {
    GPIO_TypeDef *port = rows[i].port;
    uint8_t pin = rows[i].pin;

    // Configure as input
    port->MODER &= ~(0x3U << (pin * 2));

    // Enable pull-up
    port->PUPDR &= ~(0x3U << (pin * 2));
    port->PUPDR |=  (0x1U << (pin * 2));
  }

  for (uint8_t i = 0; i < 3; i++) {
    GPIO_TypeDef *port = cols[i].port;
    uint8_t pin = cols[i].pin;

    // Configure as input (Hi-Z)
    port->MODER &= ~(0x3U << (pin * 2));

    // Disable internal pull-up/pull-down
    port->PUPDR &= ~(0x3U << (pin * 2));

    // Configure output type as push-pull
    port->OTYPER &= ~(1U << pin);

    // Preload output LOW for when pin becomes output
    port->BSRR = (1U << (pin + 16));
  }
}

uint8_t Scan_Keypad_NB(void)
{
  static uint8_t last_key = KEY_NONE;

  static const uint8_t keys[4][3] = {
    {1, 2, 3},
    {4, 5, 6},
    {7, 8, 9},
    {KEY_STAR, 0, KEY_HASH}
  };

  uint8_t key = KEY_NONE;

  // Scan each column
  for (uint8_t col = 0; col < 3; col++) {

    // Set all columns to inputs (Hi-Z)
    for (uint8_t i = 0; i < 3; i++) {
      cols[i].port->MODER &= ~(0x3U << (cols[i].pin * 2));
    }

    GPIO_TypeDef *port = cols[col].port;
    uint8_t pin = cols[col].pin;

    // Preload selected column LOW
    port->BSRR = (1U << (pin + 16));

    // Configure selected column as output
    port->MODER &= ~(0x3U << (pin * 2));
    port->MODER |=  (0x1U << (pin * 2));

    // Allow GPIO signals to settle
    systick_delayMS(10);

    // Check each row
    for (uint8_t row = 0; row < 4; row++) {
      if (!(rows[row].port->IDR & (1U << rows[row].pin))) {
        key = keys[row][col];
        break;
      }
    }

    if (key != KEY_NONE) {
      break;
    }
  }

  // Return all columns to Hi-Z
  for (uint8_t i = 0; i < 3; i++) {
    cols[i].port->MODER &= ~(0x3U << (cols[i].pin * 2));
  }

  // Reset after key release
  if (key == KEY_NONE) {
    last_key = KEY_NONE;
    return KEY_NONE;
  }

  // Don't repeat while key is held
  if (key == last_key) {
    return KEY_NONE;
  }

  last_key = key;
  return key;
}


uint8_t Read_Digit(bool special_allowed, bool echo) 
{
  uint8_t key;

  key = Scan_Keypad_NB();

  if (key == KEY_NONE) {
    return KEY_NONE;
  }

  if (!special_allowed && (key == KEY_STAR || key == KEY_HASH)) {
    return KEY_NONE;
  }

  // Echo back entered digit if echo is true
  if (echo) {
    if (key == KEY_STAR) {
      USART2_write("*");
    }
    else if (key == KEY_HASH) {
      USART2_write("#");
    }
    else {
      char str[2];
      sprintf(str, "%c", '0' + key);
      USART2_write(str);
    }
  }

  return key;
}