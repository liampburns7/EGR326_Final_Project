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

void draw_ribbon(void);
void draw_menu(const char *title, const char *const menu_options[],
               size_t num_options, uint8_t selection);
void display_home_menu(void);
void draw_instructions(const char *title, const char *instructions);

extern const char *const home_menu_options[3];
extern volatile bool menu_dirty;
extern volatile bool ribbon_dirty;
extern volatile uint8_t selected_option;


#endif // MENU_H
