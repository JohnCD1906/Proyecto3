#pragma once

/* ============================================================
 *  MOTOR TASK  —  Tareas 1 y 2
 *
 *  Tarea 1: touch (TOUCH_CH_MOTOR_UP)   → aumenta velocidad
 *  Tarea 2: touch (TOUCH_CH_MOTOR_DOWN) → disminuye velocidad
 *
 *  Al soltar el pad, la velocidad se congela en su valor actual.
 *  Rango: 0 .. MOTOR_SPEED_MAX (100)
 * ============================================================ */

/* Velocidad actual del motor — compartida con display_task */
extern volatile int motor_speed;

/* Velocidad de cambio */
#define MOTOR_STEP          1     /* unidades por ciclo  */
#define MOTOR_STEP_MS       50    /* ms entre cada paso  */

/* Prototipo de la tarea */
void task_motor(void *pv);
