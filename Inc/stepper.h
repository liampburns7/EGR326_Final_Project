#ifndef STEPPER_H
#define STEPPER_H

#include "stm32f446xx.h"
#include "systick.h"
#include <stdint.h>
#include <stdbool.h>

#define STEPPER_CW   1
#define STEPPER_CCW -1

#define IN1_PORT GPIOB
#define IN1_PIN  12U

#define IN2_PORT GPIOB
#define IN2_PIN  13U

#define IN3_PORT GPIOB
#define IN3_PIN  14U

#define IN4_PORT GPIOB
#define IN4_PIN  15U

#define STEPPER_HZ 1000 // Default frequency for stepper motor control

#define FULLSTEP true
#define WAVESTEP false

void Stepper_Init(void);

void Stepper_Write(uint8_t pattern);
void Stepper_Step(int8_t direction, bool fullstep);
void Stepper_Move(int32_t steps, bool fullstep);

void Stepper_SetSpeed(uint16_t delay_ms);
void Stepper_Rotate(float degrees, bool fullstep);

void Stepper_Start(bool fullstep);
void Stepper_Stop(void);

void Stepper_Release(void);

void Stepper_SetHome(void);

int32_t Stepper_GetPosition(void);

void Stepper_SetPosition(int32_t position);

#endif