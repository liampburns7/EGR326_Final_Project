/*
* Written by Liam Burns
* 
* Description: MAX7219 Display Driver
*
* Notes: MAX7219 is controlled via SPI with a GPIO-controlled CS pin.
*        CS Pin logic is inverted in final project HW config, use SET to select device.
*
*/

#include "MAX7219.h"

// Each bit determines whether a digit uses Code B decoding
static uint8_t decode_mask = 0xFF;

// Stores the active segments for each digit
static uint8_t segment_state[8] = {0};

/******************** REGISTER WRITE ********************/

void MAX7219_Write(uint8_t reg, uint8_t data)
{
    // Select the device
    SET_MAX_CS; // Logic inverted in final project HW config, use SET to select device

    // Send register address followed by data
    SPI_Transmit(&reg, 1);
    SPI_Transmit(&data, 1);

    // Latch the command
    RESET_MAX_CS;
}

/******************** INITIALIZATION ********************/

void MAX7219_Init(void)
{  
    // Configure CS pin as output
    MAX_CS_PORT->MODER &= ~(0x3 << (MAX_CS * 2)); // Clear mode bits
    MAX_CS_PORT->MODER |= (0x1 << (MAX_CS * 2));  // Set as output
    RESET_MAX_CS; // Initialize CS pin to high (inactive)

    // Disable display test
    MAX7219_Write(MAX7219_TEST, 0x00);

    // Enter shutdown during configuration
    MAX7219_Write(MAX7219_SHUTDOWN, 0x00);

    // Enable Code B decoding for all 8 digits
    MAX7219_Write(MAX7219_DECODE, 0xFF);

    // Set brightness 2
    MAX7219_Write(MAX7219_INTENSITY, 0x02);

    // Scan all 8 digits
    MAX7219_Write(MAX7219_SCANLIMIT, 0x07);

    // Clear display before enabling
    MAX7219_Clear();

    // Enter normal operation
    MAX7219_Write(MAX7219_SHUTDOWN, 0x01);
}

/******************** DISPLAY CONTROL ********************/


void MAX7219_SetDigit(uint8_t digit, uint8_t value, bool dp)
{
    if (digit > 7 || value > 9) {
        return;
    }

    // Enable Code B decoding for this digit if necessary
    if (!(decode_mask & (1 << digit))) {
        decode_mask |= (1 << digit);
        MAX7219_Write(MAX7219_DECODE, decode_mask);
    }

    // Reset stored raw segment data
    segment_state[digit] = 0;

    // Set decimal point if requested
    if (dp) {
        value |= 0x80;
    }

    MAX7219_Write(digit + 1, value);
}

void MAX7219_SetSegments(uint8_t digit, uint8_t segments)
{
    if (digit > 7) {
        return;
    }

    // Disable Code B decoding for this digit
    if (decode_mask & (1 << digit)) {
        decode_mask &= ~(1 << digit);
        MAX7219_Write(MAX7219_DECODE, decode_mask);
    }

    // Store current segment states
    segment_state[digit] = segments;

    // Write raw segment data
    MAX7219_Write(digit + 1, segments);
}

void MAX7219_SetSegment(uint8_t digit, uint8_t segment, bool on)
{
    if (digit > 7) {
        return;
    }

    // Start blank if previously displaying a decoded number
    uint8_t segments = (decode_mask & (1 << digit))
                       ? 0 : segment_state[digit];

    if (on) {
        segments |= segment;   // Turn segment on
    } else {
        segments &= ~segment;  // Turn segment off
    }
    MAX7219_SetSegments(digit, segments);
}

void MAX7219_ClearDigit(uint8_t digit)
{
    if (digit > 7) {
        return;
    }

    segment_state[digit] = 0;

    // Code B uses 0x0F for blank; no-decode uses 0x00
    if (decode_mask & (1 << digit)) {
        MAX7219_Write(digit + 1, 0x0F);
    } else {
        MAX7219_Write(digit + 1, 0x00);
    }
}

void MAX7219_Clear(void)
{
    for (uint8_t i = 0; i < 8; i++) {
        MAX7219_ClearDigit(i);
    }
}

void MAX7219_SetBrightness(uint8_t level)
{
    // Valid levels: 0-15
    if (level > 15) {
        return;
    }

    MAX7219_Write(MAX7219_INTENSITY, level);
}
