#include "servo_task.h"
#include "hardware_init.h"

#include <inttypes.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "SERVO_TASK";

volatile int servo_angle = 0;

void task_servo(void *pv)
{
    ESP_LOGI(TAG, "Tareas 3 y 4 iniciadas (servo en GPIO %d)", SERVO_PWM_GPIO);

    servo_set_angle(servo_angle);
    int debug_cnt = 0;

    while (1) {
        bool up   = touch_is_pressed(TOUCH_CH_SERVO_UP);
        bool down = touch_is_pressed(TOUCH_CH_SERVO_DOWN);

        if (up && !down) {
            if (servo_angle < 180) {
                servo_angle += SERVO_STEP_DEG;
                if (servo_angle > 180) servo_angle = 180;
                servo_set_angle(servo_angle);
            }
        } else if (down && !up) {
            if (servo_angle > 0) {
                servo_angle -= SERVO_STEP_DEG;
                if (servo_angle < 0) servo_angle = 0;
                servo_set_angle(servo_angle);
            }
        }

        /* Log de calibración cada ~1 s */
        if (++debug_cnt >= (1000 / SERVO_STEP_MS)) {
            debug_cnt = 0;
            ESP_LOGI(TAG, "SRV  up=%" PRIu32 "  down=%" PRIu32 "  ang=%d",
                     touch_get_value(TOUCH_CH_SERVO_UP),
                     touch_get_value(TOUCH_CH_SERVO_DOWN),
                     servo_angle);
        }

        vTaskDelay(pdMS_TO_TICKS(SERVO_STEP_MS));
    }
}
