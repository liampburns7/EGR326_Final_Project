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
#include "I2C.h"
#include "ILI9341.h"
#include "rotary_encoder.h"
#include "led.h"
#include "keypad.h"
#include "stepper.h"
#include "systick.h"
#include "button.h"
#include "menu.h"
#include <stdbool.h>

/******************** DEFINES ********************/

#define BUTTON_DEBOUNCE_MS 50

/******************** GLOBAL VARIABLES ********************/


// State machine states
typedef enum {
    SYSTEM_STATE_BOOT,
    SYSTEM_STATE_HOMING,
    SYSTEM_STATE_IDLE,
    SYSTEM_STATE_STAGE_1,
    SYSTEM_STATE_STAGE_2,
    SYSTEM_STATE_STAGE_3,
    SYSTEM_STATE_UNLOCKING,
    SYSTEM_STATE_SUCCESS,
    SYSTEM_STATE_FAULT,
    SYSTEM_STATE_PAUSE,
    SYSTEM_STATE_TIMEOUT
} SystemState_t;

/******************** FUNCTION PROTOTYPES ********************/
bool System_Init(void);
bool System_Home(void);

/******************** MAIN ********************/

int main(void)
{ 
  SystemState_t system_state = SYSTEM_STATE_BOOT;

  while (1) {
    switch (system_state) {
      case SYSTEM_STATE_BOOT:

        // Initialize system components
        if (!System_Init()) {
          system_state = SYSTEM_STATE_FAULT;
        } else {
          system_state = SYSTEM_STATE_HOMING;
        }
        break;

      case SYSTEM_STATE_HOMING:

        // Perform homing operations
        if (!System_Home()) {
          system_state = SYSTEM_STATE_FAULT;
        } else {
          system_state = SYSTEM_STATE_IDLE;
        }
        break;

      case SYSTEM_STATE_IDLE:
        // Wait for user menu input
        int32_t current_position = encoder_position;
        int32_t delta = current_position - last_encoder_position;
        
        // Build & Display Menu
        if (menu_dirty) {
          draw_menu("Select Difficulty", home_menu_options,
                    sizeof(home_menu_options) / sizeof(home_menu_options[0]), selected_option);

          
        }

        if (ribbon_dirty) {
          draw_ribbon();
          ribbon_dirty = false;
        }

        if (delta != 0) {
          last_encoder_position = current_position;

          // Calculate new selection
          int32_t new_selection = selected_option - delta;

          // Clamp selection to valid menu range
          if (new_selection < 0)
              new_selection = 0;

          if (new_selection >= 3)
              new_selection = 3 - 1;

          // Update selection if changed
          if (new_selection != selected_option) {
              selected_option = new_selection;
              menu_dirty = true;
          }
        }

        __NOP();
        
        // Handle input events (Pause, Hint, Rotary update, etc.)
        
        // Transition to next state based on user input
        // Should be a menu with difficulty selection
        // Hint button will be used to display a description of current selected difficulty
        // Pause button will not do anything
        // Rotary encoder will navigate options
        // Menu will have 3 options: Easy, Medium, Hard
        // Rotary encoder pb press selects current option

        break;

      case SYSTEM_STATE_STAGE_1:
        // Perform stage 1 operations

        // Display successive 4 digit code on screen, interval based on difficulty
          // Easy -> 1.5s, Medium -> 1s, Hard -> 0.7s

        // prompt user input (echo on 7 segment)

        // evaluate input
          // Incorrect entry resets stage and chooses a different code
          // New predetermined sequence for each reset, repeats permitted
          // If correct, transition to next stage
        break;

      case SYSTEM_STATE_STAGE_2:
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

      case SYSTEM_STATE_STAGE_3:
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

      case SYSTEM_STATE_UNLOCKING:
        // Perform unlocking operations
        break;

      case SYSTEM_STATE_SUCCESS:
        // Handle success state
        break;

      case SYSTEM_STATE_FAULT:
        // Handle fault state
        break;

      case SYSTEM_STATE_PAUSE:
        // Handle pause state
        break;

      case SYSTEM_STATE_TIMEOUT:
        // Handle timeout state
        break;

      default:
        system_state = SYSTEM_STATE_FAULT;
    }
  }
}


/******************** FUNCTION DEFINITIONS ********************/
bool System_Init(void) {
  /* System initialization */

  // DISPLAY INIT
  Display_Init();
  Rotate_Display(3); // Landscape Inverted

  // I2C INIT
  I2C1_init();


  init_encoder();

  Button_t pause_button, hint_button, encoder_button;
  Button_Init(&pause_button, GPIOA, 0, true, BUTTON_DEBOUNCE_MS);
  Button_Init(&hint_button, GPIOA, 1, true, BUTTON_DEBOUNCE_MS);
  Button_Init(&encoder_button, GPIOC, 9, true, BUTTON_DEBOUNCE_MS);





  return true; // Placeholder return value, replace with actual initialization logic
}

bool System_Home(void) {
  /* System homing */
  // Matt, you can write the stepper code for this part. It should home the stepper motor and return true if successful, false if not.

  // The stepper motor should be homed to a known position, which can be determined by moving the motor until a hall sensor is triggered. 
  // Once the limit switch is triggered, the motor should stop and set its current position as the home position.
  // If the limit switch is not triggered within a certain number of steps, the function should return false to indicate a fault.

  // Feel free to create a helper function for the homing process in the stepper driver file if needed.

  return true; // Placeholder return value, replace with actual homing logic
}


/******************** INTERRUPT EVENT HANDLERS ********************/

void EXTI9_5_IRQHandler(void) {
  /* Encoder A or B changed 
  *
  * It's important that these interrupts are handled with the
  *   same logic. Duplicating logic per-interrupt caused an 
  *   issue where the state was read twice, occasionally resulting
  *   in a percieved invalid state transition, and therefore a 
  *   "skipped" step.
  * 
  * This approach treats either rising edge simply as "Hey, the
  *   state changed. Go read both pins one time."
  */
  if (EXTI->PR & ((1U << 8) | (1U << 9))) {

    /* Clear both encoder pending flags */
    EXTI->PR = (1U << 8) | (1U << 9);

    update_encoder();
    encoder_position += get_encoder_step();
  }
}
