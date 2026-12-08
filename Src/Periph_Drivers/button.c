/**
* @file button.c
* @brief Button handling implementation
*
* @author Liam Burns
* @date 2024-06-15
* 
*/

#include "button.h"

void Button_Init(Button_t *btn,
                 GPIO_TypeDef *port,
                 uint16_t pin,
                 bool active_low,
                 uint16_t debounce_ms)
{
    // Create a Button_t structure and initialize its members
    *btn = (Button_t){0};
    btn->port = port;
    btn->pin = pin;
    btn->active_low = active_low;
    btn->debounce_ms = debounce_ms;

    // Enable clock for the GPIO port (default to GPIOA)
    RCC->AHB1ENR |= (1 << (
        port == GPIOA ? 0 : 
        port == GPIOB ? 1 : 
        port == GPIOC ? 2 :
        port == GPIOD ? 3 : 0)); 

    port->MODER &= ~(0x3 << (pin * 2));     // Clear mode bits for the pin, set to input mode (00)

    port->PUPDR &= ~(0x3 << (pin * 2));             // Clear pull-up/pull-down bits
    uint32_t pupdr_val = active_low ? 0x1 : 0x2;    // Set pull-up for active low, pull-down for active high
    port->PUPDR |= (pupdr_val << (pin * 2));        // Apply value to pin 

    // Set initial state after GPIO config 
    bool initial_state = (port->IDR & (1 << pin)) != 0U;

    if (active_low) {
        initial_state = !initial_state;
    }

    btn->raw_state = initial_state;
    btn->stable_state = initial_state;
}

void Button_Update(Button_t *btn, uint32_t now_ms)
{
    // Read the raw state of the button
    bool raw_state = (btn->port->IDR & (1 << btn->pin)) ? true : false;
    if (btn->active_low) {
        raw_state = !raw_state; // Invert for active low
    }

    // Check if the raw state has changed
    if (raw_state != btn->raw_state) {
        btn->last_change_ms = now_ms; // Update last change time
        btn->raw_state = raw_state;   // Update raw state
    }

    // Check if the debounce time has passed
    if ((now_ms - btn->last_change_ms) >= btn->debounce_ms) {
        if (btn->stable_state != btn->raw_state) {
            btn->stable_state = btn->raw_state; // Update stable state

            // Set event flags based on the new stable state
            if (btn->stable_state) {
                btn->events |= 0x01; // Button pressed event
            } else {
                btn->events |= 0x02; // Button released event
            }
        }
    }

    // Expire an unread press 250 ms after the last raw pin change.
    if (now_ms - btn->last_change_ms >= 250U) {
        btn->events &= (uint8_t)~BUTTON_EVENT_PRESSED;
    }
}

bool Button_IsPressed(const Button_t *btn) {
    return btn->stable_state;
}

bool Button_WasPressed(Button_t *btn) {
    if (btn->events & 0x01) {
        btn->events &= ~0x01; // Clear the pressed event flag
        return true;
    }
    return false;
}

bool Button_WasReleased(Button_t *btn) {
    if (btn->events & 0x02) {
        btn->events &= ~0x02; // Clear the released event flag
        return true;
    }
    return false;
}
