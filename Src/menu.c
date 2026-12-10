#include "menu.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ILI9341.h"
#include "ds3231.h"
#include "stm32f446xx.h"
#include "systick.h"

#define WATCHDOG_TEST (!(GPIOC->IDR & (1U << 10)))

const char *const home_menu_options[3] = {
  "Easy",
  "Medium",
  "Hard"
};

const char *const pause_menu_options[2] = {
  "Resume",
  "Quit"
};

volatile bool menu_dirty = true;
volatile bool ribbon_dirty = true;
volatile uint8_t selected_option = 0;

void update_ribbon(uint16_t game_time_s, bool game_paused) {
  if(!WATCHDOG_TEST){
    IWDG->KR = 0xAAAA; // Kick the dog
  }

  static uint16_t last_time_s;
  static bool last_paused;
  char time_str[10];

  if (ribbon_dirty || game_time_s != last_time_s) {
    snprintf(time_str, sizeof(time_str), "%02u:%02u",
             game_time_s / 60U, game_time_s % 60U);
    DrawStringS(140, 5, time_str, YELLOW, BLUE, DEFAULT_FONT_SIZE);
    last_time_s = game_time_s;
  }

  if (ribbon_dirty || game_paused != last_paused) {
    DrawStringS(220, 5, game_paused ? "PAUSED" : "      ",
                WHITE, BLUE, DEFAULT_FONT_SIZE);
    last_paused = game_paused;
  }

  ribbon_dirty = false;
}

void update_menu(uint8_t selection, const char *const menu_options[], uint8_t num_selections) {
  if(!WATCHDOG_TEST){
    IWDG->KR = 0xAAAA; // Kick the dog
  }

  if (!menu_dirty)
    return;

  for (uint8_t i = 0; i < num_selections; i++) {
    uint16_t x = 30;
    uint16_t y = 80 + (30 * i);
    uint8_t str_size = DEFAULT_FONT_SIZE;

    if (i == selection) {
      draw_selection(menu_options[i], str_size, x, y + 10, 10, 5, WHITE, BLACK, LEFT);
    } else {
      draw_selection(menu_options[i], str_size, x, y + 10, 10, 5, BLACK, WHITE, LEFT);
    }

    menu_dirty = false;
  }
}

void draw_ribbon(void) {
  ribbon_dirty = true;
  if(!WATCHDOG_TEST){
    IWDG->KR = 0xAAAA; // Kick the dog
  }
  Fill_Rect(0, 0, MENU_WIDTH, 30, BLUE);
  DrawStringS(140, 5, "--:--", YELLOW, BLUE, DEFAULT_FONT_SIZE);
  DrawStringS(10, 5, "Time Left:", WHITE, BLUE, DEFAULT_FONT_SIZE);
}

void clear_menu_area(void) {
  if(!WATCHDOG_TEST){
    IWDG->KR = 0xAAAA; // Kick the dog
  }
  Fill_Rect(0, 30, MENU_WIDTH, MENU_HEIGHT - 30, WHITE);
}

void draw_multiline(uint16_t x, uint16_t y, const char *instructions, uint8_t char_limit) {
  if (char_limit == 0) {
    return;
  }

  char line[char_limit + 1];
  size_t length = strlen(instructions);

  for (size_t offset = 0; offset < length; offset += char_limit) {
    sprintf(line, "%.*s", (int)char_limit, instructions + offset);
    DrawStringS(x, y, line, BLACK, WHITE, DEFAULT_FONT_SIZE);
    y += 30;
  }
}

void draw_frame(uint16_t x, uint16_t y, uint16_t w, uint16_t h, 
                uint16_t thickness, uint16_t color) {

    Draw_Line(x, y, x + w, y, thickness, color);
    Draw_Line(x, y + h, x + w, y + h, thickness, color);
    Draw_Line(x, y, x, y + h, thickness, color);
    Draw_Line(x + w, y, x + w, y + h, thickness, color);
  }

void draw_menu(const char *title, const char *const menu_options[], uint8_t num_options) 
{
  if(!WATCHDOG_TEST){
    IWDG->KR = 0xAAAA; // Kick the dog
  }
  DrawStringS(15, 40, title, BLACK, WHITE, DEFAULT_FONT_SIZE);
  Draw_HLine(65, 360, 0, 3, BLACK);

  for (size_t i = 0; i < num_options; i++) {
    draw_selection(menu_options[i], DEFAULT_FONT_SIZE, 30, 90 + 30*i, 10, 5, BLACK, WHITE, LEFT);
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
  // Clear the area where instructions will be displayed
  clear_menu_area();

  DrawStringS(10, 40, title, BLACK, WHITE, DEFAULT_FONT_SIZE);

  draw_multiline(10, 74, instructions, 25);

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

