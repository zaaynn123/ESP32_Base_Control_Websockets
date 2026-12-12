/*
 * Turns commands from the web page into motor states, and stops the base when
 * the page goes quiet (failsafe).
 *
 * Commands are plain text: "forward", "reverse", "left", "right", "stop" and
 * the keep-alive "ping". Pressing a direction starts it; pressing the same
 * direction again stops it. Drive (forward/reverse) and steering (left/right)
 * are independent.
 */
#ifndef CONTROL_H
#define CONTROL_H

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"
#include "motor.h"

/* Called from the control task whenever the motor state changes. */
typedef void (*control_state_cb_t)(void);

/* Starts the control task. The motors must already be initialised. */
esp_err_t control_start(control_state_cb_t on_state_change);

/* Queues a text command. Returns false if the command is unknown. */
bool control_post(const char *command);

/* Writes the current state as "<drive>,<steer>", e.g. "forward,left". */
void control_format_state(char *out, size_t size);

#endif /* CONTROL_H */
