#pragma once

/* ============================================================
 *  SERVO TASK  —  Tareas 3 y 4
 *
 *  Tarea 3: touch (TOUCH_CH_SERVO_UP)   → aumenta ángulo
 *  Tarea 4: touch (TOUCH_CH_SERVO_DOWN) → disminuye ángulo
 *
 *  Al soltar el pad, el ángulo se congela.
 *  Rango: 0 .. 180 grados
 * ============================================================ */

/* Ángulo actual — compartido con display_task */
extern volatile int servo_angle;

/* Velocidad de cambio */
#define SERVO_STEP_DEG      1     /* grados por ciclo  */
#define SERVO_STEP_MS       50    /* ms entre cada paso */

/* Prototipo de la tarea */
void task_servo(void *pv);
