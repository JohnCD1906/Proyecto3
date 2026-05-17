#include "motor_task.h"
#include "hardware_init.h"

#include <inttypes.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "MOTOR_TASK";

volatile int motor_speed = 0;

void task_motor(void *pv)
{
    ESP_LOGI(TAG, "Tareas 1 y 2 iniciadas (motor DC en GPIO %d)", MOTOR_PWM_GPIO);

    motor_set_speed(motor_speed);
    int debug_cnt = 0;

    while (1) {
        bool up   = touch_is_pressed(TOUCH_CH_MOTOR_UP);
        bool down = touch_is_pressed(TOUCH_CH_MOTOR_DOWN);

        if (up && !down) {
            if (motor_speed < MOTOR_SPEED_MAX) {
                motor_speed += MOTOR_STEP;
                if (motor_speed > MOTOR_SPEED_MAX) motor_speed = MOTOR_SPEED_MAX;
                motor_set_speed(motor_speed);
            }
        } else if (down && !up) {
            if (motor_speed > 0) {
                motor_speed -= MOTOR_STEP;
                if (motor_speed < 0) motor_speed = 0;
                motor_set_speed(motor_speed);
            }
        }

        /* Log de calibración cada ~1 s */
        if (++debug_cnt >= (1000 / MOTOR_STEP_MS)) {
            debug_cnt = 0;
            ESP_LOGI(TAG, "MOT  up=%" PRIu32 "  down=%" PRIu32 "  vel=%d",
                     touch_get_value(TOUCH_CH_MOTOR_UP),
                     touch_get_value(TOUCH_CH_MOTOR_DOWN),
                     motor_speed);
        }

        vTaskDelay(pdMS_TO_TICKS(MOTOR_STEP_MS));
    }
}
