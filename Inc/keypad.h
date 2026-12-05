#ifndef KEYPAD_H
#define KEYPAD_H

#include "stm32f4xx.h"
#include "systick.h"
#include "USART.h"
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>

/* Special Key Definitions */
#define KEY_STAR 10
#define KEY_HASH 12
#define KEY_NONE 0xFF

/* Keypad Row Configuration */
#define KPD_R0_PORT GPIOC
#define KPD_R0_PIN  0

#define KPD_R1_PORT GPIOC
#define KPD_R1_PIN  1

#define KPD_R2_PORT GPIOC
#define KPD_R2_PIN  2

#define KPD_R3_PORT GPIOC
#define KPD_R3_PIN  3

/* Keypad Column Configuration */
#define KPD_C0_PORT GPIOC
#define KPD_C0_PIN  4

#define KPD_C1_PORT GPIOC
#define KPD_C1_PIN  5

#define KPD_C2_PORT GPIOC
#define KPD_C2_PIN  6

void Keypad_Init(void);
uint8_t Read_Digit_NB(void);
uint8_t Read_Digit(bool special_allowed, bool echo);

#endif