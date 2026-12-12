#include "control.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define CONTROL_QUEUE_LENGTH 8
#define CONTROL_TASK_STACK   3072
#define CONTROL_TASK_PRIO    5
#define CONTROL_POLL_MS      100

static const char *TAG = "control";

typedef enum
{
    CMD_PING = 0,
    CMD_STOP,
    CMD_FORWARD,
    CMD_REVERSE,
    CMD_LEFT,
    CMD_RIGHT,
} command_t;

static const struct
{
    const char *text;
    command_t command;
} CommandTable[] = {
    {"ping", CMD_PING},       {"stop", CMD_STOP}, {"forward", CMD_FORWARD},
    {"reverse", CMD_REVERSE}, {"left", CMD_LEFT}, {"right", CMD_RIGHT},
};

static const char *const DriveName[] = {"stop", "forward", "reverse"};
static const char *const SteerName[] = {"straight", "left", "right"};

static QueueHandle_t CommandQueue;
static control_state_cb_t StateCallback;
static portMUX_TYPE StateLock = portMUX_INITIALIZER_UNLOCKED;
static drive_t Drive = DRIVE_STOP;
static steer_t Steer = STEER_STRAIGHT;

/* Pressing the active direction again returns to idle. */
static drive_t toggle_drive(drive_t current, drive_t pressed)
{
    return (current == pressed) ? DRIVE_STOP : pressed;
}

static steer_t toggle_steer(steer_t current, steer_t pressed)
{
    return (current == pressed) ? STEER_STRAIGHT : pressed;
}

static void apply(drive_t drive, steer_t steer)
{
    if (drive == Drive && steer == Steer)
    {
        return;
    }

    esp_err_t err = motor_set(drive, steer);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "motor_set failed: %s", esp_err_to_name(err));
        (void)motor_set(DRIVE_STOP, STEER_STRAIGHT);
        drive = DRIVE_STOP;
        steer = STEER_STRAIGHT;
    }

    taskENTER_CRITICAL(&StateLock);
    Drive = drive;
    Steer = steer;
    taskEXIT_CRITICAL(&StateLock);

    ESP_LOGI(TAG, "drive=%s steer=%s", DriveName[drive], SteerName[steer]);
    if (StateCallback != NULL)
    {
        StateCallback();
    }
}

static void control_task(void *arg)
{
    (void)arg;
    const TickType_t timeout = pdMS_TO_TICKS(CONFIG_BASE_FAILSAFE_TIMEOUT_MS);
    TickType_t last_message = xTaskGetTickCount();

    for (;;)
    {
        command_t command;
        if (xQueueReceive(CommandQueue, &command, pdMS_TO_TICKS(CONTROL_POLL_MS)) == pdTRUE)
        {
            last_message = xTaskGetTickCount();
            switch (command)
            {
            case CMD_STOP:
                apply(DRIVE_STOP, STEER_STRAIGHT);
                break;
            case CMD_FORWARD:
                apply(toggle_drive(Drive, DRIVE_FORWARD), Steer);
                break;
            case CMD_REVERSE:
                apply(toggle_drive(Drive, DRIVE_REVERSE), Steer);
                break;
            case CMD_LEFT:
                apply(Drive, toggle_steer(Steer, STEER_LEFT));
                break;
            case CMD_RIGHT:
                apply(Drive, toggle_steer(Steer, STEER_RIGHT));
                break;
            default: /* CMD_PING only refreshes the failsafe timer. */
                break;
            }
        }
        else if ((Drive != DRIVE_STOP || Steer != STEER_STRAIGHT) &&
                 (xTaskGetTickCount() - last_message) > timeout)
        {
            ESP_LOGW(TAG, "no message for %d ms, stopping", CONFIG_BASE_FAILSAFE_TIMEOUT_MS);
            apply(DRIVE_STOP, STEER_STRAIGHT);
        }
    }
}

esp_err_t control_start(control_state_cb_t on_state_change)
{
    StateCallback = on_state_change;
    CommandQueue  = xQueueCreate(CONTROL_QUEUE_LENGTH, sizeof(command_t));
    if (CommandQueue == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreate(control_task, "control", CONTROL_TASK_STACK, NULL, CONTROL_TASK_PRIO, NULL) != pdPASS)
    {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

bool control_post(const char *text)
{
    for (size_t i = 0; i < sizeof CommandTable / sizeof CommandTable[0]; i++)
    {
        if (strcmp(text, CommandTable[i].text) == 0)
        {
            if (xQueueSend(CommandQueue, &CommandTable[i].command, 0) != pdTRUE)
            {
                ESP_LOGW(TAG, "command queue full, dropped \"%s\"", text);
            }
            return true;
        }
    }
    return false;
}

void control_format_state(char *out, size_t size)
{
    taskENTER_CRITICAL(&StateLock);
    const drive_t drive = Drive;
    const steer_t steer = Steer;
    taskEXIT_CRITICAL(&StateLock);

    snprintf(out, size, "%s,%s", DriveName[drive], SteerName[steer]);
}
