#ifndef MENU_H
#define MENU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MENU_WIDTH  320
#define MENU_HEIGHT 240

#define DEFAULT_FONT_SIZE 2

#define CENTER 0
#define LEFT   1
#define RIGHT  2


void update_ribbon(uint16_t game_time_s, bool game_paused);
void update_menu(uint8_t selection, const char *const menu_options[], uint8_t num_selections);

void draw_ribbon(void);

void clear_menu_area(void);

void draw_multiline(uint16_t x, uint16_t y, const char *instructions, uint8_t char_limit);

void draw_menu(const char *title, const char *const menu_options[], uint8_t num_options);

void draw_instructions(const char *title, const char *instructions, 
                    const char *button_text);

void draw_selection(const char *text, uint16_t scale,
                    uint16_t x_pos, uint16_t y_pos,
                    uint16_t padding_x, uint16_t padding_y,
                    uint16_t textColor, uint16_t bgColor,
                    uint8_t justification);

void draw_frame(uint16_t x, uint16_t y, uint16_t w, uint16_t h, 
                uint16_t thickness, uint16_t color);

void display_countdown(uint8_t seconds, uint16_t x, uint16_t y, uint16_t scale);

extern const char *const home_menu_options[3];
extern const char *const pause_menu_options[2];
extern volatile bool menu_dirty;
extern volatile bool ribbon_dirty;
extern volatile uint8_t selected_option;


#endif // MENU_H
