#include "motor.h"

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_check.h"

#define PWM_MODE       LEDC_LOW_SPEED_MODE
#define PWM_TIMER      LEDC_TIMER_0
#define PWM_RESOLUTION LEDC_TIMER_10_BIT
#define PWM_MAX_DUTY   ((1U << 10) - 1U)

#define DRIVE_DUTY ((PWM_MAX_DUTY * CONFIG_BASE_DRIVE_DUTY_PERCENT) / 100U)
#define STEER_DUTY ((PWM_MAX_DUTY * CONFIG_BASE_STEER_DUTY_PERCENT) / 100U)

static const char *TAG = "motor";

/* Each PWM input has its own LEDC channel, assigned once at start-up. */
typedef enum
{
    OUT_DRIVE_FWD = 0,
    OUT_DRIVE_REV,
    OUT_STEER_LEFT,
    OUT_STEER_RIGHT,
    OUT_COUNT
} output_t;

static const int OutputPin[OUT_COUNT] = {
    [OUT_DRIVE_FWD]   = CONFIG_BASE_PIN_DRIVE_FWD,
    [OUT_DRIVE_REV]   = CONFIG_BASE_PIN_DRIVE_REV,
    [OUT_STEER_LEFT]  = CONFIG_BASE_PIN_STEER_LEFT,
    [OUT_STEER_RIGHT] = CONFIG_BASE_PIN_STEER_RIGHT,
};

static esp_err_t set_output(output_t output, uint32_t duty)
{
    const ledc_channel_t channel = (ledc_channel_t)output;
    ESP_RETURN_ON_ERROR(ledc_set_duty(PWM_MODE, channel, duty), TAG, "set duty");
    return ledc_update_duty(PWM_MODE, channel);
}

esp_err_t motor_init(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode      = PWM_MODE,
        .timer_num       = PWM_TIMER,
        .duty_resolution = PWM_RESOLUTION,
        .freq_hz         = CONFIG_BASE_PWM_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "PWM timer");

    for (int i = 0; i < OUT_COUNT; i++)
    {
        const ledc_channel_config_t channel = {
            .speed_mode = PWM_MODE,
            .channel    = (ledc_channel_t)i,
            .timer_sel  = PWM_TIMER,
            .intr_type  = LEDC_INTR_DISABLE,
            .gpio_num   = OutputPin[i],
            .duty       = 0,
            .hpoint     = 0,
        };
        ESP_RETURN_ON_ERROR(ledc_channel_config(&channel), TAG, "PWM channel %d", i);
    }

    /* Enable the drive motor driver only once its PWM inputs are low. */
    const gpio_config_t enable_pins = {
        .pin_bit_mask = (1ULL << CONFIG_BASE_PIN_DRIVE_EN_R) | (1ULL << CONFIG_BASE_PIN_DRIVE_EN_L),
        .mode         = GPIO_MODE_OUTPUT,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&enable_pins), TAG, "enable pins");
    gpio_set_level(CONFIG_BASE_PIN_DRIVE_EN_R, 1);
    gpio_set_level(CONFIG_BASE_PIN_DRIVE_EN_L, 1);
    return ESP_OK;
}

esp_err_t motor_set(drive_t drive, steer_t steer)
{
    /* Switch the active input off before the other one on. */
    switch (drive)
    {
    case DRIVE_FORWARD:
        ESP_RETURN_ON_ERROR(set_output(OUT_DRIVE_REV, 0), TAG, "drive");
        ESP_RETURN_ON_ERROR(set_output(OUT_DRIVE_FWD, DRIVE_DUTY), TAG, "drive");
        break;
    case DRIVE_REVERSE:
        ESP_RETURN_ON_ERROR(set_output(OUT_DRIVE_FWD, 0), TAG, "drive");
        ESP_RETURN_ON_ERROR(set_output(OUT_DRIVE_REV, DRIVE_DUTY), TAG, "drive");
        break;
    default:
        ESP_RETURN_ON_ERROR(set_output(OUT_DRIVE_FWD, 0), TAG, "drive");
        ESP_RETURN_ON_ERROR(set_output(OUT_DRIVE_REV, 0), TAG, "drive");
        break;
    }

    switch (steer)
    {
    case STEER_LEFT:
        ESP_RETURN_ON_ERROR(set_output(OUT_STEER_RIGHT, 0), TAG, "steer");
        ESP_RETURN_ON_ERROR(set_output(OUT_STEER_LEFT, STEER_DUTY), TAG, "steer");
        break;
    case STEER_RIGHT:
        ESP_RETURN_ON_ERROR(set_output(OUT_STEER_LEFT, 0), TAG, "steer");
        ESP_RETURN_ON_ERROR(set_output(OUT_STEER_RIGHT, STEER_DUTY), TAG, "steer");
        break;
    default:
        ESP_RETURN_ON_ERROR(set_output(OUT_STEER_LEFT, 0), TAG, "steer");
        ESP_RETURN_ON_ERROR(set_output(OUT_STEER_RIGHT, 0), TAG, "steer");
        break;
    }
    return ESP_OK;
}
