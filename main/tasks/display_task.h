#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/* ============================================================
 *  DISPLAY TASK  —  Tarea 5
 *
 *  Muestra continuamente en el LCD:
 *    · Modo normal   → velocidad motor + ángulo servo
 *    · Modo sensores → temperatura + humedad + cuenta regresiva
 * ============================================================ */

/* Mutex para acceso exclusivo al LCD */
extern SemaphoreHandle_t lcd_mutex;

void task_display(void *pv);
