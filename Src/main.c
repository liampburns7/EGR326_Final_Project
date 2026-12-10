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
  STAGE1_STATE_GET_INPUT,
  STAGE1_STATE_CORRECT,
  STAGE1_STATE_INCORRECT
} Stage1State_t;

typedef enum {
  STAGE2_STATE_INSTRUCTIONS,
  STAGE2_STATE_MATH_CHALLENGE,
  STAGE2_STATE_GET_INPUT,
  STAGE2_STATE_CORRECT,
  STAGE2_STATE_INCORRECT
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

static uint16_t game_time_seconds;
static uint32_t remaining_ms;
static uint32_t last_ms;
static bool system_paused = true;

static SystemState_t system_state;
static int last_system_state[2];

static uint8_t stage1_secret[STAGE1_NUM_DIGITS], stage1_guess[STAGE1_NUM_DIGITS];

uint8_t stage2_secret[3], stage2_guess[3];
static uint8_t stage2_problem_indices[3];
static uint8_t stage2_hints_revealed;

/******************** FUNCTION PROTOTYPES ********************/
bool System_Init(void);
bool System_Home(void);
bool System_Unlock(void);

void IWDG_Init(void);

void display_sequence(uint8_t *sequence, uint8_t length, uint16_t display_time_ms);
void get_user_sequence(uint8_t *input_buffer, uint8_t length);
void get_stage2_input(uint8_t *user_input, uint8_t length, const char *const math_problems[]);
static void draw_stage2_math(const char *const math_problems[]);
static bool wait_for_prompt(const char *title, const char *message, const char *button_text);
static void show_hint_unavailable(void);
static void blink_result_led(LED_t *led);
void calibrate_user_distance(void);
static void draw_strike_count(uint8_t strikes, uint8_t limit);
bool compare_answers(uint8_t *seq1, uint8_t *seq2, uint8_t length);

static void game_timer_start(uint16_t seconds);
static void game_timer_update(uint32_t now);
static void game_timer_set_paused(bool paused);
void game_update(bool ribbon);
void wait_for_buttons(bool help_available, bool pause_available);

/******************** MAIN ********************/

int main(void)
{ 
  system_state = SYSTEM_STATE_BOOT;
  last_system_state[0] = SYSTEM_STATE_BOOT;
  last_system_state[1] = STAGE1_STATE_INSTRUCTIONS;
  
  SystemDifficulty_t system_difficulty = SYSTEM_DIFFICULTY_EASY;
  size_t instruction_page = 0;

  while (1) {
    switch (system_state) {
      case SYSTEM_STATE_BOOT:

        // Initialize system components
        if (!System_Init()) {
          system_state = SYSTEM_STATE_FAULT;  // Fault if failure
        } else {
          system_state = SYSTEM_STATE_HOMING; // Move on to homing sequence
        }

        last_system_state[0] = SYSTEM_STATE_BOOT;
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
        draw_menu("Select Difficulty", home_menu_options, 3);
        draw_selection("Help", 2, 300, 220, 0, 0, BLACK, WHITE, RIGHT);

        last_system_state[0] = SYSTEM_STATE_HOMING;
        break;

      case SYSTEM_STATE_IDLE:
        // Wait for user menu input
        int32_t current_position = encoder_position;
        int32_t delta = current_position - last_encoder_position;
        game_timer_set_paused(true);

        char instructions_idle[3][100] = {
          "Use the knob to    highlight your sel-ection. Press to   select.",
          "There are three    stages, complete   all three before   the time runs out.",
          "Incorrect actions  will result in the current stage beingreset",
        };
        
        game_update(false);
        
        // Build & Display Menu
        update_menu(selected_option, home_menu_options, 3);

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
              game_timer_start(600);
              break;
            case 1: // Medium
              system_difficulty = SYSTEM_DIFFICULTY_MEDIUM;
              game_timer_start(450);
              break;
            case 2: // Hard
              system_difficulty = SYSTEM_DIFFICULTY_HARD;
              game_timer_start(300);
              break;
            default:
              system_state = SYSTEM_STATE_FAULT; // Invalid selection
              break;
          }
          
          instruction_page = 0;
          last_system_state[1] = STAGE1_STATE_INSTRUCTIONS;
          system_state = SYSTEM_STATE_STAGE_1; // Move to the first stage after selection
        }

        if (Button_WasPressed(&hint_button)) {
          draw_frame(40, 40, 240, 160, 3, BLACK);

          for (uint8_t i = 0; i < sizeof(instructions_idle) / sizeof(instructions_idle[0]); i++) {
            Fill_Rect(42, 42, 239, 159, WHITE);
            draw_selection("OK", 2, 160, 180, 5, 2, WHITE, BLACK, CENTER);
            draw_multiline(45, 45, instructions_idle[i], 19);

            while (!Button_WasPressed(&encoder_button)) {
              // Wait for user to press the encoder button to start
              game_update(true);
              Button_Update(&encoder_button, millis());
            }
          }

          clear_menu_area();
          draw_menu("Select Difficulty", home_menu_options, 3);
          draw_selection("Help", 2, 300, 220, 0, 0, BLACK, WHITE, RIGHT);
        }

        last_system_state[0] = SYSTEM_STATE_IDLE;
        break;

      case SYSTEM_STATE_STAGE_1:
        // set up Stage 1 vars and configuration
        Stage1State_t stage1_state = last_system_state[1];
        bool skip_sequence_display = last_system_state[0] == SYSTEM_STATE_PAUSE &&
                                     stage1_state == STAGE1_STATE_DISPLAY_SEQ;

        // instructions for Stage 1
        // Spacing may look odd. Adjustments made for readability on TFT.
        char instructions_stage1[3][100] = {
          "Memorize the sequence of 4 digits shown on the 7  segment display.",
          "Repeat the sequence usingthe keypad when prompted.",
          "A wrong entry will reset the sequence and generatea new one.",
        };

        // Create secret code if one doesn't already exist
        if (last_system_state[0] != SYSTEM_STATE_PAUSE) {
          for (uint8_t i = 0; i < STAGE1_NUM_DIGITS; i++) {
            stage1_secret[i] = rand() % 10;
          }
        }
        
        game_timer_set_paused(false);

        while (system_state == SYSTEM_STATE_STAGE_1) {
          switch (stage1_state) {
            case STAGE1_STATE_INSTRUCTIONS:
              while (instruction_page < sizeof(instructions_stage1) / sizeof(instructions_stage1[0])) {
                if (!wait_for_prompt("Stage 1 Instructions", instructions_stage1[instruction_page], "Next")) {
                  break;
                }
                instruction_page++;
              }

              if (system_state == SYSTEM_STATE_PAUSE) {
                break;
              }

              if (wait_for_prompt("Stage 1 Instructions", "Press the encoder button to start.", "Let's Go!")) {
                display_countdown(3, 128, 144, 3);
                stage1_state = STAGE1_STATE_DISPLAY_SEQ;
              }
              break;

            case STAGE1_STATE_DISPLAY_SEQ:
              game_timer_set_paused(false);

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
                            
              if (!skip_sequence_display) {
                display_sequence(stage1_secret, STAGE1_NUM_DIGITS, sequence_display_time_ms);
              }
              // Resume at the prompt once. A hint can then replay the saved code.
              skip_sequence_display = false;

              draw_instructions("Stage 1", "Sequence Displayed. Pressthe hint button to replayor continue when you're  ready to enter the code.", "Continue");

              wait_for_buttons(true, true);

              Button_WasPressed(&hint_button); // Replay Sequence, checking clears flag

              if (Button_WasPressed(&encoder_button)) {
                stage1_state = STAGE1_STATE_GET_INPUT;
              }

              if (Button_WasPressed(&pause_button)) {
                system_state = SYSTEM_STATE_PAUSE;
              }

              break;

            case STAGE1_STATE_GET_INPUT: {
              get_user_sequence(stage1_guess, STAGE1_NUM_DIGITS);

              bool correct = compare_answers(stage1_guess, stage1_secret, STAGE1_NUM_DIGITS);
              stage1_state = correct ? STAGE1_STATE_CORRECT : STAGE1_STATE_INCORRECT;
              blink_result_led(correct ? &green_led : &red_led);
              break;
            }

            case STAGE1_STATE_CORRECT:
              if (wait_for_prompt("Stage 1", "Correct! Proceeding to next stage.", "Next")) {
                system_state = SYSTEM_STATE_STAGE_2;
              }
              LED_set(&green_led, LED_OFF);
              break;

            case STAGE1_STATE_INCORRECT:
              if (wait_for_prompt("Stage 1", "Incorrect. A new sequence will be generated.", "Retry")) {
                for (uint8_t i = 0; i < STAGE1_NUM_DIGITS; i++) {
                  stage1_secret[i] = rand() % 10;
                }
                stage1_state = STAGE1_STATE_DISPLAY_SEQ;
              }
              LED_set(&red_led, LED_OFF);
              break;

            default:
              system_state = SYSTEM_STATE_FAULT;
              break;
          }
        }

        last_system_state[1] = stage1_state;
        last_system_state[0] = SYSTEM_STATE_STAGE_1;
        break;

      case SYSTEM_STATE_STAGE_2:

        Stage2State_t stage2_state = STAGE2_STATE_INSTRUCTIONS;
        if (last_system_state[0] == SYSTEM_STATE_PAUSE) {
          stage2_state = (Stage2State_t)last_system_state[1];
        } else {
          instruction_page = 0;
        }
        game_timer_set_paused(false);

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

        const char *const *math_problems;
        const uint8_t *math_answers;

        switch (system_difficulty) {
          case SYSTEM_DIFFICULTY_EASY:
            math_problems = math_probs_easy;
            math_answers = math_ans_easy;
            break;
          case SYSTEM_DIFFICULTY_MEDIUM:
            math_problems = math_probs_intermediate;
            math_answers = math_ans_intermediate;
            break;
          case SYSTEM_DIFFICULTY_HARD:
            math_problems = math_probs_hard;
            math_answers = math_ans_hard;
            break;
          default:
            system_state = SYSTEM_STATE_FAULT;
            break;
        }

        while(system_state == SYSTEM_STATE_STAGE_2) {
          switch (stage2_state) {
            case STAGE2_STATE_INSTRUCTIONS:
              while (instruction_page < sizeof(instructions_stage2) / sizeof(instructions_stage2[0])) {
                if (!wait_for_prompt("Stage 2 Instructions", instructions_stage2[instruction_page], "Next")) {
                  break;
                }
                instruction_page++;
              }

              if (system_state == SYSTEM_STATE_PAUSE) {
                break;
              }

              if (wait_for_prompt("Stage 2 Instructions", "Press the encoder button to start.", "Let's Go!")) {
                display_countdown(3, 128, 144, 3);
                stage2_state = STAGE2_STATE_MATH_CHALLENGE;
              }
              break;

            case STAGE2_STATE_MATH_CHALLENGE:
              stage2_hints_revealed = 0;
              // Save the problem choices so Resume can redraw the same equations.
              for (uint8_t i = 0; i < 3; i++) {
                uint8_t problem_index = rand() % 10;
                stage2_problem_indices[i] = problem_index;
                stage2_secret[i] = math_answers[problem_index];
              }

              stage2_state = STAGE2_STATE_GET_INPUT;
              break;

            case STAGE2_STATE_GET_INPUT: {
              draw_stage2_math(math_problems);
              get_stage2_input(stage2_guess, 3, math_problems);
              if (system_state == SYSTEM_STATE_PAUSE) {
                break;
              }

              bool correct = compare_answers(stage2_guess, stage2_secret, 3);
              stage2_state = correct ? STAGE2_STATE_CORRECT : STAGE2_STATE_INCORRECT;
              blink_result_led(correct ? &green_led : &red_led);
              break;
            }

            case STAGE2_STATE_CORRECT:
              if (wait_for_prompt("Stage 2", "Correct! Proceeding to next stage.", "Next")) {
                system_state = SYSTEM_STATE_STAGE_3;
              }
              LED_set(&green_led, LED_OFF);
              break;

            case STAGE2_STATE_INCORRECT:
              if (wait_for_prompt("Stage 2", "Incorrect. New problems will be generated.", "Retry")) {
                stage2_state = STAGE2_STATE_MATH_CHALLENGE;
              }
              LED_set(&red_led, LED_OFF);
              break;

            default:
              system_state = SYSTEM_STATE_FAULT;
              break;
          }
        }

        last_system_state[1] = stage2_state;
        last_system_state[0] = SYSTEM_STATE_STAGE_2;
        break;

      case SYSTEM_STATE_STAGE_3:
        // Perform stage 3 operations

        Stage3State_t stage3_state = STAGE3_STATE_INSTRUCTIONS;
        if (last_system_state[0] == SYSTEM_STATE_PAUSE) {
          stage3_state = (Stage3State_t)last_system_state[1];
        } else {
          instruction_page = 0;
        }
        uint8_t allowed_strikes, num_strikes = 0;
        float stop_distance, distance_tolerance;
        bool user_success = false;

        // Display instructions for Stage 3
        // Spacing may look odd. Adjustments made for readability on TFT.
        char instructions_stage3[5][100] = {
          "It's time to play a little bit of red light, green light.",
          "When prompted, place your hand in front of the box.",
          "The screen will direct you until your hand is in the proper starting position.",
          "Once your hand is in the right spot, a countdown will play and the game will begin.",
          "Hints and pausing will not be available after the game begins."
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

        while (system_state == SYSTEM_STATE_STAGE_3 && !user_success) {
          switch (stage3_state) {
            case STAGE3_STATE_INSTRUCTIONS:
              game_timer_set_paused(false);

              while (instruction_page < sizeof(instructions_stage3) / sizeof(instructions_stage3[0])) {
                if (!wait_for_prompt("Stage 3 Instructions", instructions_stage3[instruction_page], "Next")) {
                  break;
                }
                instruction_page++;
              }

              if (system_state == SYSTEM_STATE_PAUSE) {
                break;
              }

              if (wait_for_prompt("Stage 3 Instructions",
                                  "Press the encoder button to begin calibration.", "Let's Go!")) {
                display_countdown(3, 128, 144, 3);
                stage3_state = STAGE3_STATE_CALIBRATE;
              }
              break;

            case STAGE3_STATE_CALIBRATE:
              game_timer_set_paused(false);
              game_update(true);
              // Begin distance calibration
              clear_menu_area();

              calibrate_user_distance();
              clear_menu_area();
              draw_strike_count(num_strikes, allowed_strikes);

              stage3_state = STAGE3_STATE_RED_LIGHT;
              break;

            case STAGE3_STATE_RED_LIGHT:
              Ultrasonic_Update();
              game_update(true);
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
                game_update(true);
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
              game_update(true);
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
                game_update(true);
                current_position = Ultrasonic_GetDistance();

                if (current_position <= 10) {
                  Fill_Rect(0, 30, 320, 210, GREEN);
                  draw_selection("You Win!", 4, 160, 120, 2, 2, BLACK, GREEN, CENTER);
                  systick_delayMS(3000);

                  user_success = true;
                  system_state = SYSTEM_STATE_UNLOCKING; // Transition to next stage after completion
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

        last_system_state[0] = SYSTEM_STATE_STAGE_3;
        last_system_state[1] = stage3_state;
        break;

      case SYSTEM_STATE_UNLOCKING:
        // Perform unlocking operations
        game_update(true);
        Fill_Rect(0, 30, 320, 210, WHITE);
        DrawStringS(80, 165, "Unlocking...", RED, WHITE, 3);

        if (!System_Unlock()) {
          system_state = SYSTEM_STATE_FAULT;
          break;
        }
        //systick_delayMS(2000); // Simulate unlocking delay

        system_state = SYSTEM_STATE_SUCCESS; // Transition to success state after unlocking
        break;

      case SYSTEM_STATE_SUCCESS:
        // Handle success state
        game_update(true);
        Fill_Rect(0, 30, 320, 210, GREEN);
        draw_selection("You Win!", 4, 160, 120, 2, 2, BLACK, GREEN, CENTER);
        draw_selection("Congratulations!", 3, 160, 160, 2, 2, BLACK, GREEN, CENTER);

        systick_delayMS(3000); // Display success message for 3 seconds
        clear_menu_area();

        menu_dirty = true; // Mark menu as dirty to redraw on return to idle
        system_state = SYSTEM_STATE_HOMING; // Return to idle state after success
        last_system_state[0] = SYSTEM_STATE_HOMING;  // Prevent return on pause
        break;

      case SYSTEM_STATE_FAULT:
        // Handle fault state
        Fill_Screen(RED);
        DrawStringS(30, 30, "FAULT DETECTED", WHITE, RED, 2);
        clear_menu_area();

        system_state = SYSTEM_STATE_HOMING;
        break;

      case SYSTEM_STATE_PAUSE: {
        // Handle pause state
        uint8_t pause_selection = 0;
        last_encoder_position = encoder_position;
        game_timer_set_paused(true);
        clear_menu_area();

        draw_menu("GAME PAUSED", pause_menu_options, 2);
        menu_dirty = true;

        while (!Button_WasPressed(&encoder_button)) {
          update_menu(pause_selection, pause_menu_options, 2);
          game_update(true);

          current_position = encoder_position;
          delta = current_position - last_encoder_position;

          if (delta != 0) {
            last_encoder_position = current_position;

            // Calculate new selection
            int32_t new_selection = pause_selection - delta;

            // Clamp selection to valid menu range
            if (new_selection < 0)
                new_selection = 0;

            if (new_selection > 1)
                new_selection = 1;

            // Update selection if changed
            if (new_selection != pause_selection) {
                pause_selection = new_selection;
                menu_dirty = true;
            }
          }
        }

        switch (pause_selection) {
          case 0:
            system_state = last_system_state[0];
            break;
          case 1:
            system_state = SYSTEM_STATE_HOMING;
            break;
          default:
            system_state = SYSTEM_STATE_FAULT; // Invalid selection
            break;
        }

        last_system_state[0] = SYSTEM_STATE_PAUSE;
        clear_menu_area();

        break;
      }

      case SYSTEM_STATE_TIMEOUT:
        // Handle timeout state
        game_update(true);
        Fill_Rect(0, 30, 320, 210, RED);
        draw_selection("You Lose", 4, 160, 120, 2, 2, WHITE, RED, CENTER);
        draw_selection("Better luck next time!", 2, 160, 160, 2, 2, WHITE, RED, CENTER);

        systick_delayMS(3000); // Display success message for 3 seconds

        menu_dirty = true; // Mark menu as dirty to redraw on return to idle
        system_state = SYSTEM_STATE_HOMING; // Return to idle state after success
        last_system_state[0] = SYSTEM_STATE_HOMING;  // Prevent return on pause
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
  GPIOA->MODER &= ~0x03F00000;  // PA10-12 to input
  GPIOA->PUPDR &= ~0x03F00000;  // Clear bits
  GPIOA->PUPDR |= 0x01500000;   // PA10-12 Pull-up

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
    //Correct direction is cw
    Stepper_Step(STEPPER_CW, true);
    delayMS(12);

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

bool System_Unlock(void){
  for(uint32_t i = 0; i < 1500; i++){
    if(UNLOCKED_DETECTED)
    {
      Stepper_Release();
      return true;
    }
    
    Stepper_Step(STEPPER_CCW, true);
    delayMS(20);
  }
  Stepper_Release();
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

    if (Button_WasPressed(&hint_button)) {
      Fill_Rect(40, 100, 240, 40, WHITE);
      draw_frame(40, 100, 240, 40, 3, BLACK);
      draw_selection("Help Not Available", 2, 160, 120, 0, 0, BLACK, WHITE, CENTER);
    }

    if (Button_WasPressed(&pause_button)) {
      Fill_Rect(40, 100, 240, 40, WHITE);
      draw_frame(40, 100, 240, 40, 3, BLACK);
      draw_selection("Pause Not Available", 2, 160, 120, 0, 0, BLACK, WHITE, CENTER);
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

static void draw_stage2_hint(uint8_t index) {
  char hint_str[10];
  snprintf(hint_str, sizeof(hint_str), "= %02u", (unsigned)stage2_secret[index]);
  DrawStringS(180, 50 + index * 30, hint_str, RED, WHITE, 2);
}

static void draw_stage2_math(const char *const math_problems[]) {
  clear_menu_area();
  for (uint8_t i = 0; i < 3; i++) {
    DrawStringS(20, 50 + i * 30, math_problems[stage2_problem_indices[i]],
                RED, WHITE, 2);
  }
  for (uint8_t i = 0; i < stage2_hints_revealed; i++) {
    draw_stage2_hint(i);
  }
}

void get_stage2_input(uint8_t *user_input, uint8_t length, const char *const math_problems[]) {
  MAX7219_Clear();
  bool cursor_on = true;
  uint32_t last_blink = millis();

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

    while (1) {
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

      if (Button_WasPressed(&encoder_button)) {
        break;
      }

      if (Button_WasPressed(&hint_button)) {
        // Show hint on screen
        if (stage2_hints_revealed < sizeof(stage2_secret) / sizeof(stage2_secret[0])) {
          draw_stage2_hint(stage2_hints_revealed);
          stage2_hints_revealed++;
        } else {
          show_hint_unavailable();
          draw_stage2_math(math_problems);
        }
      }

      if (Button_WasPressed(&pause_button)) {
        system_state = SYSTEM_STATE_PAUSE;
        return;
      }
      
      game_update(true);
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
    game_update(true);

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
            game_update(true);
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

static void game_timer_start(uint16_t seconds) {
  remaining_ms = (uint32_t)seconds * 1000U;
  game_time_seconds = seconds;
  last_ms = millis();
}

static void game_timer_update(uint32_t now) {
  uint32_t elapsed = now - last_ms;
  last_ms = now;

  if (!system_paused) {
    remaining_ms = elapsed >= remaining_ms ? 0U : remaining_ms - elapsed;
    game_time_seconds = (remaining_ms + 999U) / 1000U;
  }

  if (game_time_seconds <= 0 && !system_paused) {
    system_state = SYSTEM_STATE_TIMEOUT;
  }
}

static void game_timer_set_paused(bool paused) {
  game_timer_update(millis());
  system_paused = paused;
}

void game_update(bool ribbon) {
  uint32_t now = millis();
  game_timer_update(now);

  if (ribbon) {
    update_ribbon(game_time_seconds, system_paused);
  }

  Button_Update(&encoder_button, now);
  Button_Update(&pause_button, now);
  Button_Update(&hint_button, now);

  IWDG->KR = 0xAAAA; // Kick the dog
}

static void show_hint_unavailable(void) {
  Fill_Rect(40, 100, 240, 40, WHITE);
  draw_frame(40, 100, 240, 40, 3, BLACK);
  draw_selection("Hint Not Available", 2, 160, 120, 0, 0, BLACK, WHITE, CENTER);
  systick_delayMS(500);
}

static void blink_result_led(LED_t *led) {
  for (uint8_t i = 0; i < 3; i++) {
    LED_set(led, LED_OFF);
    systick_delayMS(100);
    LED_set(led, LED_ON);
    systick_delayMS(100);
  }
}

static bool wait_for_prompt(const char *title, const char *message, const char *button_text) {
  draw_instructions(title, message, button_text);

  while (1) {
    wait_for_buttons(true, true);

    if (Button_WasPressed(&pause_button)) {
      Button_WasPressed(&encoder_button);
      system_state = SYSTEM_STATE_PAUSE;
      return false;
    }

    if (Button_WasPressed(&encoder_button)) {
      return true;
    }

    if (Button_WasPressed(&hint_button)) {
      show_hint_unavailable();
      draw_instructions(title, message, button_text);
    }
  }
}

void wait_for_buttons(bool help_available, bool pause_available) {
  do {
    game_update(true);

    if (!help_available) {
      // Nested conditional so as not to clear flag if help is available
      if (Button_WasPressed(&hint_button)) {
        show_hint_unavailable();
      }
    }

    if (!pause_available) {
      if (Button_WasPressed(&pause_button)) {
        Fill_Rect(40, 100, 240, 40, WHITE);
        draw_frame(40, 100, 240, 40, 3, BLACK);
        draw_selection("Pause Not Available", 2, 160, 120, 0, 0, BLACK, WHITE, CENTER);
        systick_delayMS(500);
      }
    }
  } while(((encoder_button.events | hint_button.events | pause_button.events) & BUTTON_EVENT_PRESSED) == 0U);

  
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
  */

  // Unlock PR & RLR
  IWDG->KR = 0x5555;

  // Set PR to /32 (1ms period)
  IWDG->PR = 0x3;

  // Set RLR to 3000ms
  IWDG->RLR = 3000 - 1;

  // Start Watchdog
  IWDG->KR = 0xCCCC;
}