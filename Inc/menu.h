#ifndef MENU_H
#define MENU_H

#include "stm32f446xx.h"
#include "ILI9341.h"
#include "ds3231.h"
#include "bitmap_typedefs.h"
#include <stddef.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define MENU_WIDTH  320
#define MENU_HEIGHT 240

#define DEFAULT_FONT_SIZE 2

#define CENTER 0
#define LEFT   1
#define RIGHT  2

void draw_ribbon(void);

void clear_menu_area(void);

void draw_multiline(uint16_t x, uint16_t y, const char *instructions);

void draw_menu(const char *title, const char *const menu_options[],
               size_t num_options, uint8_t selection);

void draw_instructions(const char *title, const char *instructions, 
                    const char *button_text);

void draw_selection(const char *text, uint16_t scale,
                    uint16_t x_pos, uint16_t y_pos,
                    uint16_t padding_x, uint16_t padding_y,
                    uint16_t textColor, uint16_t bgColor,
                    uint8_t justification);

extern const char *const home_menu_options[3];
extern volatile bool menu_dirty;
extern volatile bool ribbon_dirty;
extern volatile uint8_t selected_option;


#endif // MENU_H
