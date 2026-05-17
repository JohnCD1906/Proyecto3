#include "display_task.h"
#include "hardware_init.h"
#include "motor_task.h"
#include "servo_task.h"
#include "sensors_task.h"

#include <stdio.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "DISPLAY_TASK";

SemaphoreHandle_t lcd_mutex = NULL;

/* ============================================================
 *  Tarea 5 — LCD 16x2
 *
 *  Buffers de 24 bytes (no 17) por dos razones:
 *    1. ESP-IDF v6 trata los warnings como errores y se queja
 *       si snprintf con un %d pudiera teóricamente producir
 *       más bytes que el buffer (asume el peor caso de un int,
 *       que es de 11 dígitos con signo).
 *    2. Los buffers más grandes nos dan margen sin afectar al
 *       LCD, que solo muestra los primeros 16 caracteres que
 *       le enviamos antes del '\0'.
 *
 *  Cada formato está diseñado para producir exactamente 16
 *  caracteres visibles con los rangos reales de cada variable.
 * ============================================================ */
void task_display(void *pv)
{
    char line1[24], line2[24];
    bool ultimo_show = false;

    ESP_LOGI(TAG, "Tarea 5 iniciada (LCD 16x2 + PCF8574)");

    while (1) {
        if (xSemaphoreTake(lcd_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {

            /* Limpia al cambiar de modo */
            if (show_sensores != ultimo_show) {
                lcd_clear();
                ultimo_show = show_sensores;
            }

            if (show_sensores) {
                /* ---- Modo sensores ---- */
                if (temperatura == -1) {
                    /* Cabe en 16: "Temp:  ERROR    " */
                    snprintf(line1, sizeof(line1), "Temp:  ERROR    ");
                    /* Cabe en 16: "Hum:   ERROR 30s" */
                    snprintf(line2, sizeof(line2), "Hum:   ERROR %2ds",
                             sensor_countdown);
                } else {
                    /* 0xDF = '°' en la ROM del HD44780
                     * "Temp:  25 °C    "  (16 chars con temp 0-99) */
                    snprintf(line1, sizeof(line1), "Temp:  %2d %cC    ",
                             temperatura, 0xDF);
                    /* "Hum:   50 %  30s"   (16 chars) */
                    snprintf(line2, sizeof(line2), "Hum:   %2d %%  %2ds",
                             humedad, sensor_countdown);
                }
            } else {
                /* ---- Modo normal: motor + servo ----
                 * "Motor: 100 %    " (16 chars)
                 * "Servo: 180 deg  " (16 chars)               */
                snprintf(line1, sizeof(line1), "Motor: %3d %%    ", motor_speed);
                snprintf(line2, sizeof(line2), "Servo: %3d deg  ", servo_angle);
            }

            lcd_set_cursor(0, 0);
            lcd_print(line1);
            lcd_set_cursor(1, 0);
            lcd_print(line2);

            xSemaphoreGive(lcd_mutex);
        }

        vTaskDelay(pdMS_TO_TICKS(300));
    }
}
