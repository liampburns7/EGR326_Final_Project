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

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "I2C.h"
#include "ILI9341.h"
#include "MAX7219.h"
#include "RccConfig.h"
#include "button.h"
#include "ds3231.h"
#include "keypad.h"
#include "led.h"
#include "stepper.h"
#include "menu.h"
#include "rotary_encoder.h"
#include "stm32f446xx.h"
#include "systick.h"
#include "ultrasonic.h"

/******************** DEFINES ********************/

#define BUTTON_DEBOUNCE_MS 50

#define STAGE1_NUM_DIGITS 4

#define LID_CLOSED (!(GPIOA->IDR & (1U << 10)))
#define LOCKED_DETECTED (!(GPIOA->IDR & (1U << 11)))
#define UNLOCKED_DETECTED (!(GPIOA->IDR & (1U << 12)))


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

typedef enum {
  STAGE1_STATE_INSTRUCTIONS,
  STAGE1_STATE_DISPLAY_SEQ,
  STAGE1_STATE_GET_INPUT
} Stage1State_t;

typedef enum {
  STAGE2_STATE_INSTRUCTIONS,
  STAGE2_STATE_MATH_CHALLENGE,
  STAGE2_STATE_GET_INPUT
} Stage2State_t;

typedef enum {
  STAGE3_STATE_INSTRUCTIONS,
  STAGE3_STATE_CALIBRATE,
  STAGE3_STATE_RED_LIGHT,
  STAGE3_STATE_GREEN_LIGHT,
  STAGE3_STATE_SUCCESS
} Stage3State_t;

typedef enum {
  SYSTEM_DIFFICULTY_EASY,
  SYSTEM_DIFFICULTY_MEDIUM,
  SYSTEM_DIFFICULTY_HARD
} SystemDifficulty_t;

Button_t pause_button, hint_button, encoder_button;
LED_t red_led, green_led;

uint16_t game_time_seconds;

/******************** FUNCTION PROTOTYPES ********************/
bool System_Init(void);
bool System_Home(void);

void IWDG_Init(void);

void display_sequence(uint8_t *sequence, uint8_t length, uint16_t display_time_ms);
void get_user_sequence(uint8_t *input_buffer, uint8_t length);
void get_stage2_input(uint8_t *user_input, uint8_t length);
void calibrate_user_distance(void);
static void draw_strike_count(uint8_t strikes, uint8_t limit);
bool compare_answers(uint8_t *seq1, uint8_t *seq2, uint8_t length);

void game_update(bool ribbon);

/******************** MAIN ********************/

int main(void)
{ 
  SystemState_t system_state = SYSTEM_STATE_BOOT;
  SystemDifficulty_t system_difficulty = SYSTEM_DIFFICULTY_EASY;

  while (1) {
    switch (system_state) {
      case SYSTEM_STATE_BOOT:

        // Initialize system components
        if (!System_Init()) {
          system_state = SYSTEM_STATE_FAULT;  // Fault if failure
        } else {
          system_state = SYSTEM_STATE_HOMING; // 
        }
        break;

      case SYSTEM_STATE_HOMING:

        // Perform homing operations
        DrawStringS(50, 108, "Homing...", BLACK, WHITE, 3);

        if (!System_Home()) {
          system_state = SYSTEM_STATE_FAULT;
          break;
        }

        system_state = SYSTEM_STATE_IDLE;

        clear_menu_area();
        draw_ribbon();
        draw_menu("Select Difficulty", home_menu_options);
        draw_selection("Help", 2, 300, 220, 0, 0, BLACK, WHITE, RIGHT);

        break;

      case SYSTEM_STATE_IDLE:
        // Wait for user menu input
        int32_t current_position = encoder_position;
        int32_t delta = current_position - last_encoder_position;
        
        game_update(false);
        
        // Build & Display Menu
        update_menu(selected_option, home_menu_options);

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

        if (Button_WasPressed(&encoder_button)) {
          // Transition to next state based on selected option
          switch (selected_option) {
            case 0: // Easy
              system_difficulty = SYSTEM_DIFFICULTY_EASY;
              game_time_seconds = 600;
              break;
            case 1: // Medium
              system_difficulty = SYSTEM_DIFFICULTY_MEDIUM;
              game_time_seconds = 450;
              break;
            case 2: // Hard
              system_difficulty = SYSTEM_DIFFICULTY_HARD;
              game_time_seconds = 300;
              break;
            default:
              system_state = SYSTEM_STATE_FAULT; // Invalid selection
              break;
          }

          system_state = SYSTEM_STATE_STAGE_1; // Move to the first stage after selection
        }

        break;

      case SYSTEM_STATE_STAGE_1:
        // set up Stage 1 vars and configuration
        Stage1State_t stage1_state = STAGE1_STATE_INSTRUCTIONS;
        bool entry_match = false;
        uint8_t stage1_secret[STAGE1_NUM_DIGITS], stage1_guess[STAGE1_NUM_DIGITS];

        // Display instructions for Stage 1
        // Spacing may look odd. Adjustments made for readability on TFT.
        char instructions_stage1[3][100] = {
          "Memorize the sequence of 4 digits shown on the 7  segment display.",
          "Repeat the sequence usingthe keypad when prompted.",
          "A wrong entry will reset the sequence and generatea new one.",
        };

        // Create secret code
        for (uint8_t i = 0; i < STAGE1_NUM_DIGITS; i++) {
          stage1_secret[i] = rand() % 10;
        }

        while (!entry_match && system_state != SYSTEM_STATE_FAULT) {
          switch (stage1_state) {
            case STAGE1_STATE_INSTRUCTIONS:

              for (uint8_t i = 0; i < sizeof(instructions_stage1) / sizeof(instructions_stage1[0]); i++) {
                draw_instructions("Stage 1 Instructions", instructions_stage1[i], "Next");

                while (!Button_WasPressed(&encoder_button)) {
                  // Wait for user to press the encoder button to start
                  game_update(true);
                  Button_Update(&encoder_button, millis());
                }
              }

              draw_instructions("Stage 1 Instructions", "Press the encoder button to start.", "Let's Go!");

              while (!Button_WasPressed(&encoder_button)) {
                  // Wait for user to press the encoder button to start
                  game_update(true);
                  Button_Update(&encoder_button, millis());
              }

              display_countdown(3, 128, 144,3);

              stage1_state = STAGE1_STATE_DISPLAY_SEQ;
              
              break;
            
            case STAGE1_STATE_DISPLAY_SEQ:

              uint16_t sequence_display_time_ms;
              
              // Set display time based on difficulty
              switch (system_difficulty) {
                case SYSTEM_DIFFICULTY_EASY:
                  sequence_display_time_ms = 1500;
                  break;
                case SYSTEM_DIFFICULTY_MEDIUM:
                  sequence_display_time_ms = 1000;
                  break;
                case SYSTEM_DIFFICULTY_HARD:
                  sequence_display_time_ms = 700;
                  break;
                default:
                  system_state = SYSTEM_STATE_FAULT; // Invalid difficulty
                  break;
              }

              game_update(true);
              
              display_sequence(stage1_secret, STAGE1_NUM_DIGITS, sequence_display_time_ms);

              draw_instructions("Stage 1", "Sequence Displayed. Pressthe hint button to replayor continue when you're  ready to enter the code.", "Continue");

              //NOTE: This portion of the code was edited because the program kept skipping past getting the user input
              bool hint_pressed = false;
              bool encoder_pressed = false;

              while (!(hint_pressed = Button_WasPressed(&hint_button)) && !(encoder_pressed = Button_WasPressed(&encoder_button))) {
                draw_ribbon();
                Button_Update(&hint_button, millis());
                Button_Update(&encoder_button, millis());
              }

              if (hint_pressed) {
                break; // Replay sequence
              }

              if (encoder_pressed) {
                stage1_state = STAGE1_STATE_GET_INPUT;
              }
              
              //First version potion begin
              /*
              while (!Button_WasPressed(&hint_button) && !Button_WasPressed(&encoder_button)) {
                game_update(true);
                Button_Update(&hint_button, millis());
                Button_Update(&encoder_button, millis());
              }
                

              if (Button_WasPressed(&hint_button)) {
                break; // Replay sequence
              }

              if (Button_WasPressed(&encoder_button)) {
                stage1_state = STAGE1_STATE_GET_INPUT;
              }
              */
              break;

            case STAGE1_STATE_GET_INPUT:

              // Get user input from keypad
              get_user_sequence(stage1_guess, STAGE1_NUM_DIGITS);

              // Compare user input with secret code
              entry_match = compare_answers(stage1_guess, stage1_secret, STAGE1_NUM_DIGITS);

              if (entry_match) {
                draw_instructions("Stage 1", "Correct! Proceeding to next stage.", "Next");

                while (!Button_WasPressed(&encoder_button)) {
                  game_update(true);
                  Button_Update(&encoder_button, millis());
                }

                system_state = SYSTEM_STATE_STAGE_2; // Move to next stage

              } else {
                draw_instructions("Stage 1", "Incorrect. A new sequence will be generated.", "Retry");

                while (!Button_WasPressed(&encoder_button)) {
                  game_update(true);
                  Button_Update(&encoder_button, millis());
                }

                // Generate a new secret code
                for (uint8_t i = 0; i < STAGE1_NUM_DIGITS; i++) {
                  stage1_secret[i] = rand() % 10;
                }

                stage1_state = STAGE1_STATE_DISPLAY_SEQ; // Replay with new sequence
              }


              break;
            
            default:
              system_state = SYSTEM_STATE_FAULT;
              break;
          }
        }

        break;

      case SYSTEM_STATE_STAGE_2:

        Stage2State_t stage2_state = STAGE2_STATE_INSTRUCTIONS;
        entry_match = false;
        uint8_t stage2_secret[3], stage2_guess[3];

        // Display instructions for Stage 2
        // Spacing may look odd. Adjustments made for readability on TFT.
        char instructions_stage2[4][100] = {
          "Solve the math problems  to unlock the next stage.",
          "You will be asked to     enter a combination of 3 digits (0-39).",
          "Enter the correct answersto proceed. A wrong entrywill reset the challenge.",
          "Use the encoder dial to  select the answer and    press the encoder button to submit."
        };

        const char *const math_probs_easy[10] = {
          "7 + 8",
          "24 - 9",
          "6 * 4",
          "36 / 4",
          "13 + 19",
          "17 - 8",
          "7 * 5",
          "28 / 7",
          "16 + 12",
          "31 - 14"
        };

        const char *const math_probs_intermediate[10] = {
          "5 * 6 - 8",
          "18 / 3 + 7",
          "4 * (3 + 5)",
          "36 / (2 + 4)",
          "7 + 4 * 6",
          "30 - 3 * 7",
          "(15 + 9) / 3",
          "8 * 4 - 13",
          "2 * 9 + 11",
          "45 / 5 * 3"
        };

        const char *const math_probs_hard[10] = {
          "8 * 3 / 2 + 5",
          "3 * (9 - 4)+2",
          "36 / 3 / 2",
          "7 - 2 * (-4)",
          "5 * 5 - 5 * 5",
          "48 / (2 * 3)",
          "2*(3*(4+1))",
          "6 + 18 / 3*2",
          "39 - (7+4)*3",
          "8 - (3 - 12)"
        };

        const uint8_t math_ans_easy[10] = {
          15, 15, 24, 9, 32, 9, 35, 4, 28, 17
        };

        const uint8_t math_ans_intermediate[10] = {
          22, 13, 32, 6, 31, 9, 8, 19, 29, 27
        };

        const uint8_t math_ans_hard[10] = {
          17, 17, 6, 15, 0, 8, 30, 18, 6, 17
        };

        while(!entry_match && system_state != SYSTEM_STATE_FAULT) {
          switch (stage2_state) {
            case STAGE2_STATE_INSTRUCTIONS:
              for (uint8_t i = 0; i < sizeof(instructions_stage2) / sizeof(instructions_stage2[0]); i++) {
                draw_instructions("Stage 2 Instructions", instructions_stage2[i], "Next");

                while (!Button_WasPressed(&encoder_button)) {
                  // Wait for user to press the encoder button to start
                  update_ribbon(&game_time_seconds, 0);
                  Button_Update(&encoder_button, millis());
                }
              }

              draw_instructions("Stage 2 Instructions", "Press the encoder button to start.", "Let's Go!");
              
              while (!Button_WasPressed(&encoder_button)) {
                // Wait for user to press the encoder button to start
                update_ribbon(&game_time_seconds, 0);
                Button_Update(&encoder_button, millis());
              }

              display_countdown(3, 128, 144,3);
              
              stage2_state = STAGE2_STATE_MATH_CHALLENGE;
              break;

            case STAGE2_STATE_MATH_CHALLENGE:
              // Generate a new math challenge based on difficulty
              clear_menu_area();

              for (uint8_t i = 0; i < 3; i++) {
                uint8_t rand_index = rand() % 10;
                switch (system_difficulty) {
                  case SYSTEM_DIFFICULTY_EASY:
                    DrawStringS(20, 50 + i * 30, math_probs_easy[rand_index], RED, WHITE, 2);
                    stage2_secret[i] = math_ans_easy[rand_index];
                    break;
                  case SYSTEM_DIFFICULTY_MEDIUM:
                    DrawStringS(20, 50 + i * 30, math_probs_intermediate[rand_index], RED, WHITE, 2);
                    stage2_secret[i] = math_ans_intermediate[rand_index];
                    break;
                  case SYSTEM_DIFFICULTY_HARD:
                    DrawStringS(20, 50 + i * 30, math_probs_hard[rand_index], RED, WHITE, 2);
                    stage2_secret[i] = math_ans_hard[rand_index];
                    break;
                  default:
                    system_state = SYSTEM_STATE_FAULT; // Invalid difficulty
                    break;
                }
              }

              stage2_state = STAGE2_STATE_GET_INPUT;
              break;

            case STAGE2_STATE_GET_INPUT:
              get_stage2_input(stage2_guess, 3);

              entry_match = compare_answers(stage2_guess, stage2_secret, 3);

              if (entry_match) {
                draw_instructions("Stage 2", "Correct! Proceeding to next stage.", "Next");

                while (!Button_WasPressed(&encoder_button)) {
                  update_ribbon(&game_time_seconds, 0);
                  Button_Update(&encoder_button, millis());
                }

                system_state = SYSTEM_STATE_STAGE_3; // Move to next stage

              } else {
                draw_instructions("Stage 2", "Incorrect. New problems will be generated.", "Retry");

                while (!Button_WasPressed(&encoder_button)) {
                  update_ribbon(&game_time_seconds, 0);
                  Button_Update(&encoder_button, millis());
                }

                stage2_state = STAGE2_STATE_MATH_CHALLENGE; // Replay with new challenge
              }

              break;
            
            default:
              system_state = SYSTEM_STATE_FAULT;
              break;
          }
        }

        system_state = SYSTEM_STATE_STAGE_3; // Transition to next stage after completion
        break;

      case SYSTEM_STATE_STAGE_3:
        // Perform stage 3 operations

        Stage3State_t stage3_state = STAGE3_STATE_CALIBRATE;
        uint8_t allowed_strikes, num_strikes = 0;
        float stop_distance, distance_tolerance;
        bool user_success = false;

        // Display instructions for Stage 3
        // Spacing may look odd. Adjustments made for readability on TFT.
        char instructions_stage3[4][100] = {
          "It's time to play a little bit of red light, green light.",
          "When prompted, place your hand in front of the box.",
          "The screen will direct you until your hand is in the proper starting position.",
          "Once your hand is in the right spot, a countdown will play and the game will begin."
        };

        switch(system_difficulty) {
          case SYSTEM_DIFFICULTY_EASY:
            distance_tolerance = 15;
            allowed_strikes = 3;
            break;

          case SYSTEM_DIFFICULTY_MEDIUM:
            distance_tolerance = 12;
            allowed_strikes = 2;
            break;

          case SYSTEM_DIFFICULTY_HARD:
            distance_tolerance = 10;
            allowed_strikes = 1;
            break;

          default:
            system_state = SYSTEM_STATE_FAULT;
        }

        while(system_state != SYSTEM_STATE_FAULT && !user_success) {
          switch (stage3_state) {
            case STAGE3_STATE_INSTRUCTIONS:
              for (uint8_t i = 0; i < sizeof(instructions_stage3) / sizeof(instructions_stage3[0]); i++) {
                draw_instructions("Stage 3 Instructions", instructions_stage3[i], "Next");

                while (!Button_WasPressed(&encoder_button)) {
                  // Wait for user to press the encoder button to start
                  update_ribbon(&game_time_seconds, 0);
                  Button_Update(&encoder_button, millis());
                }
              }

              draw_instructions("Stage 3 Instructions", "Press the encoder button to begin calibration.", "Let's Go!");
              
              while (!Button_WasPressed(&encoder_button)) {
                // Wait for user to press the encoder button to start
                update_ribbon(&game_time_seconds, 0);
                Button_Update(&encoder_button, millis());
              }

              display_countdown(3, 128, 144,3);

              stage3_state = STAGE3_STATE_CALIBRATE;
              break;

            case STAGE3_STATE_CALIBRATE:
              // Begin distance calibration
              clear_menu_area();

              calibrate_user_distance();
              clear_menu_area();
              draw_strike_count(num_strikes, allowed_strikes);

              stage3_state = STAGE3_STATE_RED_LIGHT;
              break;

            case STAGE3_STATE_RED_LIGHT:
              Ultrasonic_Update();
              stop_distance = Ultrasonic_GetDistance();

              LED_set(&red_led, LED_ON);
              LED_set(&green_led, LED_OFF);

              draw_selection(" RED LIGHT ", 4, 160, 120, 5, 5, BLACK, RED, CENTER);
              uint32_t red_start_ms = millis();
              uint16_t red_light_ms = 0;
              bool outside_tolerance = false;

              switch(system_difficulty) {
                case SYSTEM_DIFFICULTY_EASY:
                  red_light_ms = 2000 + rand() % 1001;
                  break;

                case SYSTEM_DIFFICULTY_MEDIUM:
                  red_light_ms = 2000 + rand() % 2001;
                  break;

                case SYSTEM_DIFFICULTY_HARD:
                  red_light_ms = 3000 + rand() % 2001;
                  break;

                default:
                  system_state = SYSTEM_STATE_FAULT;
              }

              while (millis() - red_start_ms < red_light_ms) {
                Ultrasonic_Update();
                float delta = Ultrasonic_GetDistance() - stop_distance;
                bool moved = delta > distance_tolerance || delta < -distance_tolerance;
                if (!moved) {
                  outside_tolerance = false;
                } else if (!outside_tolerance) {
                  outside_tolerance = true;
                  num_strikes++;
                  draw_strike_count(num_strikes, allowed_strikes);
                  
                  for (uint8_t i = 0; i < 3; i++) {
                    LED_set(&red_led, LED_OFF);
                    systick_delayMS(100);
                    LED_set(&red_led, LED_ON);
                    systick_delayMS(100);
                  }
                }

                if (num_strikes >= allowed_strikes) {
                  Fill_Rect(0, 30, 320, 210, RED);
                  draw_selection("Game Over", 4, 160, 120, 2, 2, WHITE, RED, CENTER);
                  draw_selection("Try Again", 3, 160, 160, 2, 2, WHITE, RED, CENTER);
                  systick_delayMS(3000);
                  break;
                }
              }

              if (num_strikes >= allowed_strikes) {
                stage3_state = STAGE3_STATE_CALIBRATE;
                num_strikes = 0;
              } else {
                stage3_state = STAGE3_STATE_GREEN_LIGHT;
              }

              break;

            case STAGE3_STATE_GREEN_LIGHT:
              LED_set(&green_led, LED_ON);
              LED_set(&red_led, LED_OFF);
              draw_selection("GREEN LIGHT", 4, 160, 120, 5, 5, BLACK, GREEN, CENTER);
              
              uint32_t green_start_ms = millis();
              uint16_t green_light_ms = 0;

              switch(system_difficulty) {
                case SYSTEM_DIFFICULTY_EASY:
                  green_light_ms = 3000 + rand() % 2001;
                  break;

                case SYSTEM_DIFFICULTY_MEDIUM:
                  green_light_ms = 2000 + rand() % 2001;
                  break;

                case SYSTEM_DIFFICULTY_HARD:
                  green_light_ms = 1500 + rand() % 1501;
                  break;

                default:
                  system_state = SYSTEM_STATE_FAULT;
              }

              while (millis() - green_start_ms < green_light_ms) {
                Ultrasonic_Update();
                current_position = Ultrasonic_GetDistance();

                if (current_position <= 10) {
                  Fill_Rect(0, 30, 320, 210, RED);
                  draw_selection("You Win!", 4, 160, 120, 2, 2, WHITE, RED, CENTER);
                  draw_selection("Congratulations!", 3, 160, 160, 2, 2, WHITE, RED, CENTER);
                  systick_delayMS(3000);

                  user_success = true;
                  break;
                } else {
                  stage3_state = STAGE3_STATE_RED_LIGHT;
                }
              }
              break;

            default:
              system_state = SYSTEM_STATE_FAULT;
              break;
          }
        }

        system_state = SYSTEM_STATE_UNLOCKING; // Transition to next stage after completion

        break;

      case SYSTEM_STATE_UNLOCKING:
        // Perform unlocking operations

        DrawStringS(80, 165, "Unlocking...", RED, WHITE, 2);

        __NOP(); // Placeholder for unlocking operations
        systick_delayMS(2000); // Simulate unlocking delay

        system_state = SYSTEM_STATE_SUCCESS; // Transition to success state after unlocking
        break;

      case SYSTEM_STATE_SUCCESS:
        // Handle success state
        Fill_Screen(GREEN);
        DrawStringS(30, 30, "You Win!", WHITE, GREEN, 2);

        __NOP(); // Placeholder for success operations
        systick_delayMS(3000); // Display success message for 3 seconds

        menu_dirty = true; // Mark menu as dirty to redraw on return to idle
        system_state = SYSTEM_STATE_IDLE; // Return to idle state after success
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

  IWDG_Init();
  IWDG->KR = 0xAAAA; // Kick the dog

  /* System initialization */
  SysClockConfig(); // Increase Clock Speed
  Timebase_Init();  // Systick timebase init

  // DISPLAY INIT
  Display_Init();
  Rotate_Display(1); // Landscape Inverted

  // 7 SEGMENT INIT
  MAX7219_Init();
  MAX7219_Clear();

  // KEYPAD INIT
  Keypad_Init();

  // I2C INIT
  I2C1_init();

  // ROTARY ENCODER INIT
  init_encoder();

  // Stepper Motor
  Stepper_Init();
  
  // ULTRASONIC INIT
  Ultrasonic_Init();

  // LEDS INIT (Change red to GPIOC14, green to GPIOC15 for project implementation)
  LED_init(&red_led, GPIOC, 12, NULL);
  LED_init(&green_led, GPIOC, 13, NULL);
  
  // Set up buttons
  Button_Init(&pause_button, GPIOA, 0, true, BUTTON_DEBOUNCE_MS);
  Button_Init(&hint_button, GPIOA, 1, true, BUTTON_DEBOUNCE_MS);
  Button_Init(&encoder_button, GPIOC, 9, true, BUTTON_DEBOUNCE_MS);

  // Hall Effect Sensors
  RCC->AHB1ENR |= (1U << 0);
  GPIOA->MODER &= ~0x03F00000;  //PA10-12 to input
  GPIOA->PUPDR &= ~0x03F00000;  //Clear bits
  GPIOA->PUPDR |= 0x01500000;   //PA10-12 Pull-ups on

  // Seed random based on current RTC seconds. Should be random enough.
  // Replace with a static integer for repeatability
  srand(get_current_seconds());

  return true; // Placeholder return value, replace with actual initialization logic
}

bool System_Home(void) {
  //Wait while the lid is still open
  //while(!(LID_CLOSED));

  // Rotate toward locked position
  for(uint32_t i = 0; i < 1500; i++)
  {
    /*
    // Check that lid is still closed
    if(!LID_CLOSED)
    {
      Stepper_Release();
      return false;
    }
    */

    // Check if home position has been reached
    if(LOCKED_DETECTED)
    {
      Stepper_Release();
      Stepper_SetHome();
      return true;
    }

    Stepper_Step(STEPPER_CW, false);
    delayMS(10);
  }
  Stepper_Release();
  /* System homing */
  // Matt, you can write the stepper code for this part. It should home the stepper motor and return true if successful, false if not.

  // The stepper motor should be homed to a known position, which can be determined by moving the motor until a hall sensor is triggered. 
  // Once the limit switch is triggered, the motor should stop and set its current position as the home position.
  // If the limit switch is not triggered within a certain number of steps, the function should return false to indicate a fault.

  // Feel free to create a helper function for the homing process in the stepper driver file if needed.

  return false;
}

void display_sequence(uint8_t *sequence, uint8_t length, uint16_t display_time_ms) {
  MAX7219_Clear();

  for(uint8_t i=0; i < length; ++i){
    MAX7219_SetDigit(7-i, sequence[i], false);
  }

  systick_delayMS(display_time_ms);
  /* Display a sequence of digits on the 7-segment display */
  
  MAX7219_Clear();
  // Implement logic to display the sequence of digits on the 7 segment display for the specified time

  return;
}

void get_user_sequence(uint8_t *user_sequence, uint8_t length) {
  uint8_t index = 0;
  uint8_t key;
  bool cursor_on = true;
  uint32_t last_blink = millis();

  // Check whether the sequencu fits on the display
  if (user_sequence == NULL || length == 0 || length > 8) {
    return;
  }

  // Clear display and turn on first cursor
  MAX7219_Clear();
  MAX7219_SetSegments(7, 0x08);

  // Continue until all digits have been entered
  while (index < length) {

    uint32_t now = millis();

    // Toggle cursor every 500 ms
    if ((uint32_t)(now - last_blink) >= 500) {

      last_blink = now;
      cursor_on = !cursor_on;

      MAX7219_SetSegments(7 - index, cursor_on ? 0x08 : 0x00);
    }

    // Poll keypad
    key = Read_Digit(false, false);

    if (key != KEY_NONE && key <= 9) {

      // Store entered digit
      user_sequence[index] = key;
      
      // Replace cursor with entered number
      MAX7219_SetDigit(7 - index, key, false);

      index++;

      // Illuminate next cursor
      if (index < length) {

        cursor_on = true;
        last_blink = millis();

        MAX7219_SetSegments(7 - index, 0x08);
      }
    }
  }

  //Small pause before clearing the display so that the last
  //digit is visible on the screen.
  delayMS(200);
  MAX7219_Clear();
  /* Get user input sequence from keypad */
  // Implement logic to read user input from the keypad and store it in user_sequence
  // This function should echo the user input on the 7-segment display as they enter it
  // Blink the bottom 2 segments of the current digit on the 7-segment display to indicate that the user can enter a digit
}

void get_stage2_input(uint8_t *user_input, uint8_t length) {
  MAX7219_Clear();
  bool cursor_on = true;
  uint32_t last_blink = millis();
  uint8_t current_num = 0;


  /* Get user input sequence for stage 2 using rotary encoder */
  
  // Implement logic to read user input from the rotary encoder and store it in user_sequence
  // This function should echo the user input on the 7-segment display as they enter it
  // Blink the bottom 2 segments of the current digit on the 7-segment display to indicate that the user can enter a digit

  for (uint8_t i = 0; i < length; i++) {
    // Wait for user to select a digit using the rotary encoder
    // Use encoder_position to determine the selected digit
    // Use encoder_button to confirm the selection
    int32_t selected_answer = 0;
    int32_t previous_position = encoder_position;

    // Determine which 7-seg positions to display the text
    uint8_t tens_digit = 7 - (3 * i);
    uint8_t ones_digit = 6 - (3 * i);

    // Fill in digits with initial 00
    MAX7219_SetDigit(tens_digit, 0, false);
    MAX7219_SetDigit(ones_digit, 0, false);

    cursor_on = true;
    last_blink = millis();
    while (!Button_WasPressed(&encoder_button)) {
      uint32_t now = millis();

      //Calculate the change in encoder position
      int32_t delta = encoder_position - previous_position;
      previous_position = encoder_position;


      // Toggle current number every 1000ms
      if ((uint32_t)(now - last_blink) >= 1000) {
        last_blink = now;
        cursor_on = !cursor_on;

        if(cursor_on){
          MAX7219_SetDigit(tens_digit, selected_answer/10, false);
          MAX7219_SetDigit(ones_digit, selected_answer % 10, false);
        } else {
          MAX7219_SetSegments(tens_digit, 0x00);
          MAX7219_SetSegments(ones_digit, 0x00);
        }
      }
      
      //Update selected answer if encoder rotation detected
      if(delta != 0){
        //Update the selected answer based on the delta
        selected_answer += delta;

        //Wrap around selected answer if out of range
        if(selected_answer < 0){
          selected_answer = 39 - 0;
        }
        else if(selected_answer > 39){
          selected_answer = selected_answer - 39;
        }

        //Update the 7-segment display
        MAX7219_SetDigit(tens_digit, selected_answer/10, false);
        MAX7219_SetDigit(ones_digit, selected_answer % 10, false);
      }
      
      update_ribbon(&game_time_seconds, 0);
      Button_Update(&encoder_button, millis());
    }

    // Store the users answer
    user_input[i] = selected_answer;

    // Ensure confirmed answer remains visible
    MAX7219_SetDigit(tens_digit, selected_answer / 10, false);
    MAX7219_SetDigit(ones_digit, selected_answer % 10, false);
  }
  //Small pause before clearing the display so that the last
  //digit is visible on the screen.
  systick_delayMS(200);
  MAX7219_Clear();
}

static void draw_strike_count(uint8_t strikes, uint8_t limit) {
  char text[20];
  snprintf(text, sizeof(text), "Strikes: %u/%u", (unsigned)strikes, (unsigned)limit);
  DrawStringS(10, MENU_HEIGHT - 22, text, BLACK, WHITE, 2);
}

void calibrate_user_distance(void) {
  clear_menu_area();

  uint8_t last_state = 0;
  uint8_t state;
  char countdown_str[10];

  while (1) {
    Ultrasonic_Update();

    float distance = Ultrasonic_GetDistance();

    // Determine current distance state
    if (distance > 85) {
      state = 1;
    } else if (distance < 65) {
      state = 2;
    } else {
      state = 3;
    }

    // Only redraw when state changes
    if (state != last_state) {

      last_state = state;

      if (state == 1) {
        draw_selection("Move Closer", 4, 160, 120,
                       5, 5, BLACK, RED, CENTER);

      } else if (state == 2) {
        draw_selection(" Move Away ", 4, 160, 120,
                       5, 5, BLACK, RED, CENTER);

      } else if (state == 3) {
        draw_selection("Stay there!", 4, 160, 120,
                       5, 5, BLACK, GREEN, CENTER);

        uint8_t countdown = 3;

        while (countdown > 0) {
          sprintf(countdown_str, "%d...", countdown);

          draw_selection(countdown_str, 4, 120, 210,
                         5, 5, BLACK, WHITE, CENTER);

          uint32_t start_ms = millis();

          // Interruptible one-second delay
          while (millis() - start_ms < 1000U) {
            Ultrasonic_Update();
            distance = Ultrasonic_GetDistance();

            if (distance < 65 || distance > 85) {
              break;
            }
          }

          if (distance < 65 || distance > 85) {
            break;
          }

          countdown--;
        }

        // Calibration successful
        if (countdown == 0) {
          return;
        }

        // Calibration cancelled
        clear_menu_area();
        last_state = 0;
      }
    }
  }
}

bool compare_answers(uint8_t *seq1, uint8_t *seq2, uint8_t length) {
  /* Compare two sequences of digits */
  
  // Implement logic to compare the two sequences
  for (uint8_t i = 0; i < length; i++) {
    if (seq1[i] != seq2[i]) {
      return false;
    }
  }
  return true;
}

void game_update(bool ribbon) {
  if (ribbon)
    update_ribbon(&game_time_seconds, true);

  Button_Update(&encoder_button, millis());
  Button_Update(&pause_button, millis());
  Button_Update(&hint_button, millis());

  IWDG->KR = 0xAAAA; // Kick the dog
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
  if (EXTI->PR & ((1U << 7) | (1U << 8))) {

    /* Clear both encoder pending flags */
    EXTI->PR = (1U << 7) | (1U << 8);

    update_encoder();
    encoder_position += get_encoder_step();
  }
}

/******************** WATCHDOG ********************/

void IWDG_Init(void) {
  /* Initialization sequence for independent watchdog
  *
  * 3 second timeout:
  * PSC -> /32
  * RL -> 3000
  * */

  // Unlock PR & RLR
  IWDG->KR = 0x5555;

  // Set PR to /32 (1ms period)
  IWDG->PR = 0x3;

  // Set RLR to 3000ms
  IWDG->RLR = 3000 - 1;

  // Start Watchdog
  IWDG->KR = 0xCCCC;
}