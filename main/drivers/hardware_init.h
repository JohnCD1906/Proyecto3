#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "driver/ledc.h"
#include "esp_err.h"

/* ============================================================
 *  PINES — Touch pads del ESP32
 *  El nuevo driver v6 no acepta canal 0; usamos 1-9.
 * ============================================================ */
#define TOUCH_CH_MOTOR_UP       9    /* GPIO 32 */
#define TOUCH_CH_MOTOR_DOWN     4    /* GPIO 13 */
#define TOUCH_CH_SERVO_UP       6    /* GPIO 14 */
#define TOUCH_CH_SERVO_DOWN     7    /* GPIO 27 */

/* --- PWM (LEDC) --- */
#define MOTOR_PWM_GPIO          19
#define SERVO_PWM_GPIO          18

/* --- Botón + DHT11 --- */
#define BUTTON_GPIO             5
#define DHT11_GPIO              26

/* --- LCD I2C --- */
#define LCD_I2C_ADDR            0x27   /* Si no responde, probar 0x3F */
#define I2C_SCL_PIN             22
#define I2C_SDA_PIN             21
#define I2C_PORT_NUM            I2C_NUM_0
#define I2C_FREQ_HZ             100000

/* ============================================================
 *  LEDC — Servo (Timer 0, Canal 0 — 50 Hz, 13 bits)
 * ============================================================ */
#define LEDC_SERVO_TIMER        LEDC_TIMER_0
#define LEDC_SERVO_CHANNEL      LEDC_CHANNEL_0
#define LEDC_SERVO_RES          LEDC_TIMER_13_BIT
#define LEDC_SERVO_FREQ_HZ      50
#define SERVO_DUTY_0DEG         204
#define SERVO_DUTY_180DEG       1024

/* ============================================================
 *  LEDC — Motor DC (Timer 1, Canal 1 — 5 kHz, 10 bits)
 * ============================================================ */
#define LEDC_MOTOR_TIMER        LEDC_TIMER_1
#define LEDC_MOTOR_CHANNEL      LEDC_CHANNEL_1
#define LEDC_MOTOR_RES          LEDC_TIMER_10_BIT
#define LEDC_MOTOR_FREQ_HZ      5000
#define MOTOR_DUTY_MAX          1023
#define MOTOR_SPEED_MAX         100

#define LEDC_MODE               LEDC_LOW_SPEED_MODE

/* ============================================================
 *  TOUCH — umbral de detección sobre el valor SMOOTH
 *
 *  Con duración de muestreo de 20 ms, los valores típicos son:
 *    · Pad libre   →  alrededor de 700 - 1500
 *    · Pad tocado  →  alrededor de 100 - 400
 *
 *  CALIBRACIÓN: los logs imprimen los valores cada segundo.
 *  Pon TOUCH_DETECT_THR aproximadamente a la mitad entre el
 *  valor libre y el valor tocado de tus pads.
 * ============================================================ */
#define TOUCH_DETECT_THR        500

/* Resultado DHT11 */
typedef struct {
    int       temperatura;
    int       humedad;
    esp_err_t status;
} dht11_data_t;

/* ============================================================
 *  PROTOTIPOS
 * ============================================================ */
void servo_hw_init(void);
void servo_set_angle(int angle);

void motor_hw_init(void);
void motor_set_speed(int speed);

void     touch_hw_init(void);
bool     touch_is_pressed(int channel);
uint32_t touch_get_value(int channel);   /* valor RAW para calibrar */

void button_hw_init(void);

void         dht11_hw_init(void);
dht11_data_t dht11_read(void);

void lcd_hw_init(void);
void lcd_clear(void);
void lcd_set_cursor(uint8_t row, uint8_t col);
void lcd_print(const char *str);
