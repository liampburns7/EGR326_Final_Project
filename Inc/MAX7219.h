#ifndef MAX7219_H
#define MAX7219_H

#include <stdint.h>
#include <stdbool.h>
#include "spi.h"

// Control register addresses
#define MAX7219_DECODE     0x09
#define MAX7219_INTENSITY  0x0A
#define MAX7219_SCANLIMIT  0x0B
#define MAX7219_SHUTDOWN   0x0C
#define MAX7219_TEST       0x0F

// Segment Masks
#define MAX7219_SEG_A   (1 << 6)
#define MAX7219_SEG_B   (1 << 5)
#define MAX7219_SEG_C   (1 << 4)
#define MAX7219_SEG_D   (1 << 3)
#define MAX7219_SEG_E   (1 << 2)
#define MAX7219_SEG_F   (1 << 1)
#define MAX7219_SEG_G   (1 << 0)
#define MAX7219_SEG_DP  (1 << 7)

// Pin definitions
#define MAX_CS_PORT  GPIOB  // example "C" for port c
#define MAX_CS       6U     // example 12U for pin 12

// Macros to control the CS pin
#define SET_MAX_CS   (MAX_CS_PORT->BSRR = (1U << (MAX_CS + 16U)))
#define RESET_MAX_CS (MAX_CS_PORT->BSRR = (1U << MAX_CS))

// Driver functions
void MAX7219_Init(void);
void MAX7219_Write(uint8_t reg, uint8_t data);
void MAX7219_SetSegment(uint8_t digit, uint8_t segment, bool on);
void MAX7219_SetSegments(uint8_t digit, uint8_t segments);
void MAX7219_SetDigit(uint8_t digit, uint8_t value, bool dp);
void MAX7219_SetBrightness(uint8_t level);
void MAX7219_ClearDigit(uint8_t digit);
void MAX7219_Clear(void);

#endif
