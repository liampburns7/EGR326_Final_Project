#ifndef __BUTTON_H__
#define __BUTTON_H__

#include "stm32f446xx.h"
#include <stdbool.h>

#define BUTTON_EVENT_PRESSED  0x01
#define BUTTON_EVENT_RELEASED 0x02

typedef struct {
    GPIO_TypeDef *port;     // GPIO port
    uint16_t pin;           // GPIO pin number
    bool active_low;        // true if button is active low, false if active high

    uint16_t debounce_ms;     // Debounce time in milliseconds
    uint32_t last_change_ms;    // Last time the button state changed

    bool raw_state;          // Raw state of the button (pressed or not)
    bool stable_state;       // Stable state of the button (after debouncing)

    uint8_t events;            // Event flags (bitmask)
} Button_t;

/**
* @brief Configure GPIO and initialize button state
* @param btn Pointer to Button_t structure
* @param port GPIO port
* @param pin GPIO pin number
* @param active_low true if button is active low, false if active high
* @param debounce_ms Debounce time in milliseconds
*/
void Button_Init(Button_t *btn,
                 GPIO_TypeDef *port,
                 uint16_t pin,
                 bool active_low,
                 uint16_t debounce_ms);

/**
* @brief Update one button
* @param btn Pointer to Button_t structure
* @param now_ms Current time in milliseconds
*/
void Button_Update(Button_t *btn, uint32_t now_ms);

/**
* @brief Query button state
* @param btn Pointer to Button_t structure
* @return true if button is pressed, false otherwise
*/
bool Button_IsPressed(const Button_t *btn);

/**
* @brief Consume button events
* @param btn Pointer to Button_t structure
* @return true if button event occurred, false otherwise
*/
bool Button_WasPressed(Button_t *btn);

/**
* @brief Consume button events
* @param btn Pointer to Button_t structure
* @return true if button event occurred, false otherwise
*/
bool Button_WasReleased(Button_t *btn);

#endif // __BUTTON_H__