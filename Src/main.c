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
#include "spi.h"
#include "i2c.h"
#include "ILI9341.h"
#include "led.h"
#include "keypad.h"
#include "stepper.h"
#include "systick.h"
#include "button.h"
#include <stdbool.h>

/******************** DEFINES ********************/

#define BUTTON_DEBOUNCE_MS 50

/******************** GLOBAL VARIABLES ********************/

// State machine states
typedef enum {
    BOOT,
    HOMING,
    IDLE,
    STAGE_1,
    STAGE_2,
    STAGE_3,
    UNLOCKING,
    SUCCESS,
    FAULT,
    PAUSE,
    TIMEOUT
} SystemState_t;

/******************** FUNCTION PROTOTYPES ********************/
bool System_Init(void);
bool System_Home(void);

/******************** MAIN ********************/

int main(void)
{ 
  SystemState_t system_state = BOOT;

  switch (system_state) {
    case BOOT:

      // Initialize system components
      if (!System_Init()) {
        system_state = FAULT;
      } else {
        system_state = HOMING;
      }
      break;

    case HOMING:

      // Perform homing operations
      if (!System_Home()) {
        system_state = FAULT;
      } else {
        system_state = IDLE;
      }
      break;

    case IDLE:
      // Wait for user menu input
      
      // Build & Display Menu
      
      // Handle input events (Pause, Hint, Rotary update, etc.)
      
      // Transition to next state based on user input
      // Should be a menu with difficulty selection
      // Hint button will be used to display a description of current selected difficulty
      // Pause button will not do anything
      // Rotary encoder will navigate options
      // Menu will have 3 options: Easy, Medium, Hard
      // Rotary encoder pb press selects current option

      break;

    case STAGE_1:
      // Perform stage 1 operations

      // Display successive 4 digit code on screen, interval based on difficulty
        // Easy -> 1.5s, Medium -> 1s, Hard -> 0.7s

      // prompt user input (echo on 7 segment)

      // evaluate input
        // Incorrect entry resets stage and chooses a different code
        // New predetermined sequence for each reset, repeats permitted
        // If correct, transition to next stage
      break;

    case STAGE_2:
      // Perform stage 2 operations

      // Select predetermined combination of 3 digits 0-39 (difficulty based)
      // Display corresponding math challenges for the digits
      // Wait for user to select "ready"
      // Echo user input on 7 segment display, show instructions on LCD
      // User must press encoder pb to submit entry
      // invalid entry gives red LED feedback, must retry same digit
      // correct entry gives green LED feedback, move to next digit
      // If all 3 digits are correct, transition to next stage
      break;

    case STAGE_3:
      // Perform stage 3 operations

      // Display initial instructions on LCD
        // Show live distance feedback in color, progress bar?
        // LEDs will "breathe" blue when not in range, green when in correct zone
      
      // Once user is within the correct distance, begin red light green light
        // Show status with LEDs and LCD

      // Alternative idea: distance guessing game
      // Tolerance tightens per difficulty, feedback period shortens based on difficulty
      // LCD prints distance to hit, counts down, and green light allows user to move
      
      break;

    case UNLOCKING:
      // Perform unlocking operations
      break;

    case SUCCESS:
      // Handle success state
      break;

    case FAULT:
      // Handle fault state
      break;

    case PAUSE:
      // Handle pause state
      break;

    case TIMEOUT:
      // Handle timeout state
      break;

    default:
      system_state = FAULT;
  }
}


/******************** FUNCTION DEFINITIONS ********************/


/******************** INTERRUPT EVENT HANDLERS ********************/
