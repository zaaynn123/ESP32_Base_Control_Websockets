#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include "esp_err.h"

/* Mounts the SPIFFS partition and starts the HTTP server:
 *   GET /    the control page (index.html from SPIFFS)
 *   GET /ws  WebSocket for commands and state updates */
esp_err_t web_server_start(void);

/* Sends the current motor state to every connected WebSocket client. Safe to
 * call from any task. */
void web_server_broadcast_state(void);

#endif /* WEB_SERVER_H */
