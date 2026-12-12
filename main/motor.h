/*
 * Motor outputs for a base with one drive motor and one steering motor, each
 * on an H-bridge driver with two PWM inputs (for example a BTS7960).
 */
#ifndef MOTOR_H
#define MOTOR_H

#include "esp_err.h"

typedef enum
{
    DRIVE_STOP = 0,
    DRIVE_FORWARD,
    DRIVE_REVERSE,
} drive_t;

typedef enum
{
    STEER_STRAIGHT = 0,
    STEER_LEFT,
    STEER_RIGHT,
} steer_t;

/* Configures the PWM outputs with every motor stopped, then enables the drive
 * motor driver. */
esp_err_t motor_init(void);

/* Sets both motors. Never drives both inputs of one H-bridge at once. */
esp_err_t motor_set(drive_t drive, steer_t steer);

#endif /* MOTOR_H */
