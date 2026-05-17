#include "sensors_task.h"
#include "hardware_init.h"

#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "SENSORS_TASK";

volatile int  temperatura      = 0;
volatile int  humedad          = 0;
volatile bool show_sensores    = false;
volatile int  sensor_countdown = 0;

SemaphoreHandle_t button_sem = NULL;

/* ============================================================
 *  ISR del botón con DEBOUNCE por software
 *
 *  Guarda el tiempo del último disparo válido. Si llega un
 *  disparo nuevo a menos de 200 ms, se ignora (es rebote).
 *  Si pasaron más de 200 ms, es una pulsación real → libera
 *  el semáforo y actualiza el timestamp.
 *
 *  Esto evita que un solo "click" mecánico se cuente como
 *  varias pulsaciones (rebote) o que se quede llenando la
 *  cola de eventos y bloquee pulsaciones futuras.
 * ============================================================ */
#define DEBOUNCE_US 200000   /* 200 ms */

static volatile int64_t last_press_us = 0;

static void IRAM_ATTR button_isr(void *arg)
{
    int64_t now = esp_timer_get_time();
    if (now - last_press_us < DEBOUNCE_US) {
        return;   /* ignora rebote */
    }
    last_press_us = now;

    BaseType_t higher_task_woken = pdFALSE;
    xSemaphoreGiveFromISR(button_sem, &higher_task_woken);
    portYIELD_FROM_ISR(higher_task_woken);
}

void sensors_task_init(void)
{
    button_sem = xSemaphoreCreateBinary();
    gpio_isr_handler_add(BUTTON_GPIO, button_isr, NULL);
    ESP_LOGI(TAG, "ISR del botón registrada en GPIO %d (debounce 200 ms)",
             BUTTON_GPIO);
}

void task_sensors(void *pv)
{
    ESP_LOGI(TAG, "Tarea 6 iniciada (botón GPIO %d, DHT11 GPIO %d)",
             BUTTON_GPIO, DHT11_GPIO);

    while (1) {
        xSemaphoreTake(button_sem, portMAX_DELAY);
        ESP_LOGI(TAG, "Botón presionado → leyendo DHT11");

        dht11_data_t medicion = { .status = ESP_FAIL };
        for (int intento = 0; intento < 3; intento++) {
            medicion = dht11_read();
            if (medicion.status == ESP_OK) break;
            ESP_LOGW(TAG, "DHT11 falló (intento %d/3) — revisa cableado y pull-up 4.7kΩ",
                     intento + 1);
            vTaskDelay(pdMS_TO_TICKS(2000));
        }

        if (medicion.status == ESP_OK) {
            temperatura = medicion.temperatura;
            humedad     = medicion.humedad;
            ESP_LOGI(TAG, "DHT11 → Temp: %d°C  Hum: %d%%",
                     temperatura, humedad);
        } else {
            temperatura = -1;
            humedad     = -1;
            ESP_LOGE(TAG, "DHT11 no respondió tras 3 intentos");
        }

        show_sensores    = true;
        sensor_countdown = SENSOR_DISPLAY_SECONDS;

        for (int s = SENSOR_DISPLAY_SECONDS; s > 0; s--) {
            sensor_countdown = s;
            vTaskDelay(pdMS_TO_TICKS(1000));
        }

        show_sensores    = false;
        sensor_countdown = 0;
        ESP_LOGI(TAG, "Fin 30 s → volviendo a pantalla normal");
    }
}
