#ifndef ROTARY_ENCODER_H
#define ROTARY_ENCODER_H

#include "stm32f446xx.h"

#define ENCODER_GPIO_PORT GPIOC
#define ENCODER_PIN_A 8
#define ENCODER_PIN_B 9

void init_encoder(void);
void update_encoder(void);
int8_t get_encoder_transition(void);
int8_t get_encoder_step(void);

extern volatile int32_t encoder_position, last_encoder_position;

#endif // ROTARY_ENCODER_H