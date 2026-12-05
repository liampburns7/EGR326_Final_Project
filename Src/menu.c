#include "menu.h"

#include <stdio.h>
#include <string.h>

#include "ILI9341.h"
#include "ds3231.h"
#include "stm32f446xx.h"
#include "systick.h"

const char *const home_menu_options[3] = {
  "Easy",
  "Medium",
  "Hard"
};

volatile bool menu_dirty = true;
volatile bool ribbon_dirty = true;
volatile uint8_t selected_option = 0;

void draw_ribbon(void) {
  static DateTime displayed_time;
  DateTime current_time;
  get_datetime(&current_time);

  if (!ribbon_dirty &&
      current_time.year == displayed_time.year &&
      current_time.month == displayed_time.month &&
      current_time.day == displayed_time.day &&
      current_time.hours == displayed_time.hours &&
      current_time.minutes == displayed_time.minutes) {
    return;
  }

  char date_str[20], time_str[20];
  sprintf(date_str, "%02d/%02d/%02d", current_time.month, current_time.day, current_time.year);
  sprintf(time_str, "%02d:%02d", current_time.hours, current_time.minutes);

  Fill_Rect(0, 0, MENU_WIDTH, 30, BLUE);
  DrawStringS(10, 5, date_str, WHITE, BLUE, DEFAULT_FONT_SIZE);
  DrawStringS(240, 5, time_str, WHITE, BLUE, DEFAULT_FONT_SIZE);

  displayed_time = current_time;
  ribbon_dirty = false;
}

void clear_menu_area(void) {
  Fill_Rect(0, 30, MENU_WIDTH, MENU_HEIGHT - 30, WHITE);
}

void draw_multiline(uint16_t x, uint16_t y, const char *instructions) {
  if (strlen(instructions) > 25) {
    // If the instructions string is too long, wrap to next line
    for (size_t i = 0; i < strlen(instructions); i += 25) {
      char line[26] = {0}; // +1 for null termination
      strncpy(line, instructions + i, 25);
      DrawStringS(x, y + (i / 25) * 30, line, BLACK, WHITE, DEFAULT_FONT_SIZE);
    }
  }
}

void draw_menu(const char *title, const char *const menu_options[],
               uint8_t num_options, uint8_t selection) 
{
  if (menu_dirty) {
    DrawStringS(15, 40, title, BLACK, WHITE, DEFAULT_FONT_SIZE);
    Draw_HLine(65, 360, 0, 3, BLACK);

    for (uint8_t i = 0; i < num_options; i++) {
      uint16_t x = 30;
      uint16_t y = 80 + (30 * i);
      uint8_t str_size = DEFAULT_FONT_SIZE;

      if (i == selection) {
        draw_selection(menu_options[i], str_size, x + 60, y + 10, 10, 5, WHITE, BLACK, LEFT);
      } else {
        draw_selection(menu_options[i], str_size, x + 60, y + 10, 10, 5, BLACK, WHITE, LEFT);
      }
    }

    menu_dirty = false;
  }
}

void draw_selection(const char *text, uint16_t scale,
                    uint16_t x_pos, uint16_t y_pos,
                    uint16_t padding_x, uint16_t padding_y,
                    uint16_t textColor, uint16_t bgColor,
                    uint8_t justification) {

  uint16_t text_w = strlen(text) * 6 * scale;
  uint16_t text_h = 8 * scale;

  uint16_t btn_w = text_w + 2 * padding_x;
  uint16_t btn_h = text_h + 2 * padding_y;

  uint16_t btn_x;
  uint16_t btn_y = y_pos - btn_h / 2;

  switch (justification) {
    case LEFT:
      btn_x = x_pos;
      break;

    case RIGHT:
      btn_x = x_pos - btn_w;
      break;

    case CENTER:
    default:
      btn_x = x_pos - btn_w / 2;
      break;
  }

  Fill_Rect(btn_x, btn_y, btn_w, btn_h, bgColor);
  DrawStringS(btn_x + padding_x, btn_y + padding_y, text, textColor, bgColor, scale);
}

void draw_instructions(const char *title, const char *instructions, const char *button_text) {

  // Update the ribbon to show the current date and time
  draw_ribbon();

  // Clear the area where instructions will be displayed
  clear_menu_area();

  DrawStringS(10, 40, title, BLACK, WHITE, DEFAULT_FONT_SIZE);

  draw_multiline(10, 74, instructions);

  draw_selection(button_text, DEFAULT_FONT_SIZE, 160, 210, 20, 10, WHITE, BLACK, CENTER);
}

void display_countdown(uint8_t seconds, uint16_t x, uint16_t y, uint16_t scale) {
  uint8_t countdown = seconds;
  char countdown_str[10];

  while (countdown > 0) {
    sprintf(countdown_str, "%d...", countdown);
    DrawStringS(x, y, countdown_str, RED, WHITE, scale);
    systick_delayMS(1000);
    countdown--;
  }
}

