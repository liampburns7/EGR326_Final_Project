/*
* Main File: Lab X, Part X
* 
* Written by Liam Burns
* 
* Description: 
*
* Notes: 
*
*/

/******************** INCLUDES ********************/

#include "stm32f446xx.h"
#include "USART.h"
#include "stepper.h"
#include "systick.h"
#include "button.h"
#include <stdbool.h>
#include "i2c.h"

/******************** DEFINES ********************/

#define BUTTON_DEBOUNCE_MS 50
#define BUTTON1_PIN 0
#define SLAVE_ADDR 0x69

/******************** GLOBAL VARIABLES ********************/


/******************** FUNCTION PROTOTYPES ********************/
bool Toggle_Slave_LED();

/******************** MAIN ********************/

int main(void)
{ 
  Timebase_Init();
  I2C1_init();

  Button_t button1;
  Button_Init(&button1, GPIOC, BUTTON1_PIN, true, BUTTON_DEBOUNCE_MS);

  while(1) {
    uint32_t now_ms = millis();
    Button_Update(&button1, now_ms);

    if (Button_WasPressed(&button1)) {
      Toggle_Slave_LED();
    }
  }
}


/******************** FUNCTION DEFINITIONS ********************/
bool Toggle_Slave_LED() {
  static bool led_state = false;
  led_state = !led_state;

  uint8_t data = led_state ? 0x1 : 0x2; 
  return I2C1_byteWrite(SLAVE_ADDR, 0x00, data);
}

/******************** INTERRUPT EVENT HANDLERS ********************/
