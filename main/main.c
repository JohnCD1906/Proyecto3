/*
 * ============================================================
 *  Proyecto No. 3  —  Manejo de periféricos con ESP32
 *  ESP-IDF v6.x
 *
 *  Tareas que corren en paralelo:
 *    1+2. task_motor    → Touch UP/DOWN → velocidad motor DC
 *    3+4. task_servo    → Touch UP/DOWN → ángulo servo
 *    5.   task_display  → LCD continuo (motor + servo)
 *    6.   task_sensors  → Botón → DHT11 → LCD 30 s
 * ============================================================
 */

#include "hardware_init.h"
#include "motor_task.h"
#include "servo_task.h"
#include "display_task.h"
#include "sensors_task.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"

static const char *TAG = "MAIN";

void app_main(void)
{
    /* Silenciar los warnings ruidosos del I2C cuando hay
     * timeouts ocasionales. El LCD sigue funcionando bien;
     * estos warnings solo llenan el monitor. */
    esp_log_level_set("i2c.common", ESP_LOG_NONE);
    esp_log_level_set("i2c.master", ESP_LOG_NONE);

    ESP_LOGI(TAG, "=== Proyecto No. 3 — ESP32 ===");

    /* ---- Mutex del LCD (antes de crear las tareas) ---------- */
    lcd_mutex = xSemaphoreCreateMutex();

    /* ---- Inicializar periféricos ---------------------------- */
    motor_hw_init();    /* PWM del motor DC                     */
    servo_hw_init();    /* PWM del servo                        */
    touch_hw_init();    /* 4 canales de touch                   */
    button_hw_init();   /* Push-button + servicio ISR global    */
    dht11_hw_init();    /* DHT11                                */
    lcd_hw_init();      /* LCD 16x2 con PCF8574                 */

    /* ---- Registrar la ISR del botón (tras button_hw_init) -- */
    sensors_task_init();

    /* ---- Crear las 4 tareas --------------------------------- */
    /* Prioridades: sensores (botón) > motor = servo > display    */
    xTaskCreate(task_sensors, "Sensors", 4096, NULL, 5, NULL);
    xTaskCreate(task_motor,   "Motor",   3072, NULL, 4, NULL);
    xTaskCreate(task_servo,   "Servo",   3072, NULL, 4, NULL);
    xTaskCreate(task_display, "Display", 3072, NULL, 3, NULL);

    ESP_LOGI(TAG, "Sistema corriendo. 4 tareas activas.");
}
