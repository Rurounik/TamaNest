/* TamaNest motion sensor (QMI8658): on only while a classic toy wants shakes (motion.c). */
#pragma once
#include <stdbool.h>

bool motion_on(void);     /* switch the accelerometer on (false: no sensor) */
void motion_off(void);    /* back to powered down */
bool motion_jolt(void);   /* read one sample (call every ~10 ms): true = a shake */
void motion_keys(void);   /* a button changed: ignore the sensor for a moment (pressing jolts the board) */
