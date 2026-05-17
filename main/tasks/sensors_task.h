#pragma once

#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/* ============================================================
 *  SENSORS TASK  —  Tarea 6
 *
 *  Push-button (ISR) → lee DHT11 (temp + hum) →
 *  Activa display de sensores por 30 segundos.
 *
 *  Nota: el enunciado dice ADC. Aquí usamos DHT11 (sensor real
 *  que tiene el equipo). Si necesitas ADC, basta con cambiar
 *  dht11_read() por adc_oneshot_read() — la estructura es igual.
 * ============================================================ */

#define SENSOR_DISPLAY_SECONDS  30

/* Variables compartidas con display_task */
extern volatile int  temperatura;
extern volatile int  humedad;
extern volatile bool show_sensores;
extern volatile int  sensor_countdown;

/* Semáforo binario ISR → tarea */
extern SemaphoreHandle_t button_sem;

/* Prototipos */
void sensors_task_init(void);   /* Crea semáforo y registra ISR */
void task_sensors(void *pv);
