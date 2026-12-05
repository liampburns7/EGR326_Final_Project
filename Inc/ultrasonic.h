#ifndef ULTRASONIC_H
#define ULTRASONIC_H

#include <stdint.h>

/******************** FUNCTION PROTOTYPES ********************/

void Ultrasonic_Init(void);
void Ultrasonic_Update(void);
float Ultrasonic_GetDistance(void);

#endif