#include "menu.h"

const char *const home_menu_options[3] = {
  "Easy",
  "Medium",
  "Hard"
};

volatile bool menu_dirty = true;
volatile bool ribbon_dirty = true;
volatile uint8_t selected_option = 0;

void draw_ribbon(void) {
  // Draw a ribbon at the top of the screen with current date and time from RTC
  DateTime current_time, previous_time;
  get_datetime(&current_time);

  if (current_time.hours != previous_time.hours ||
      current_time.minutes != previous_time.minutes) {
    ribbon_dirty = true;
    previous_time = current_time;
  }

  if (ribbon_dirty) {
    DateTime current_time;
    get_datetime(&current_time);

    char date_str[20], time_str[20];
    sprintf(date_str, "%02d/%02d/%02d", current_time.month, current_time.day, current_time.year);
    sprintf(time_str, "%02d:%02d", current_time.hours, current_time.minutes);

    // Draw ribbon background
    Fill_Rect(0, 0, 320, 30, BLUE);
    DrawStringS(10, 5, date_str, WHITE, BLUE, 2);
    DrawStringS(240, 5, time_str, WHITE, BLUE, 2);

    ribbon_dirty = false;
  }
  
}

void draw_menu(const char *title, const char *const menu_options[],
               size_t num_options, uint8_t selection) {

  if (menu_dirty) {
    DrawStringS(15, 40, title, BLACK, WHITE, 2);
    Draw_HLine(65, 360, 0, 3, BLACK);

    for (size_t i = 0; i < num_options; i++) {
        uint16_t x = 30;
        uint16_t y = 80 + (30 * i);
        uint8_t str_size = 2;

        if (i == selection) {
        DrawStringS(x, y, menu_options[i], WHITE, BLACK, str_size);
        } else {
        DrawStringS(x, y, menu_options[i], BLACK, WHITE, str_size);
        }
    }

    menu_dirty = false;
  }
  
}

void display_home_menu(void) {
    // Clear the screen
    Fill_Screen(BLACK);

    // Display the home menu options
    DrawStringS(10, 10, "Select Difficulty:", WHITE, BLACK, 2);
}

