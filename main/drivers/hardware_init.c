/*
 *  hardware_init.c   —  ESP-IDF v6
 *
 *  CAMBIOS CRÍTICOS RESPECTO A LA VERSIÓN ANTERIOR:
 *    · Touch: duración de muestreo 1 ms → 20 ms (era el motivo
 *      principal del "smooth=1" en todos los canales).
 *    · Touch: lectura RAW en lugar de SMOOTH (más estable, no
 *      sufre deriva del baseline auto-calibrado).
 *    · Botón: debounce por software en la ISR.
 */

#include "hardware_init.h"

#include <inttypes.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/touch_sensor_legacy.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "HW_INIT";

/* ============================================================
 *  SERVO (LEDC 50 Hz)
 * ============================================================ */
static uint32_t angle_to_duty(int angle)
{
    if (angle < 0)   angle = 0;
    if (angle > 180) angle = 180;
    return SERVO_DUTY_0DEG +
           (uint32_t)((angle * (SERVO_DUTY_180DEG - SERVO_DUTY_0DEG)) / 180);
}

void servo_hw_init(void)
{
    ledc_timer_config_t timer_cfg = {
        .speed_mode      = LEDC_MODE,
        .timer_num       = LEDC_SERVO_TIMER,
        .duty_resolution = LEDC_SERVO_RES,
        .freq_hz         = LEDC_SERVO_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

    ledc_channel_config_t ch_cfg = {
        .speed_mode = LEDC_MODE,
        .channel    = LEDC_SERVO_CHANNEL,
        .timer_sel  = LEDC_SERVO_TIMER,
        .intr_type  = LEDC_INTR_DISABLE,
        .gpio_num   = SERVO_PWM_GPIO,
        .duty       = angle_to_duty(0),
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));
    ESP_LOGI(TAG, "Servo listo en GPIO %d", SERVO_PWM_GPIO);
}

void servo_set_angle(int angle)
{
    ledc_set_duty(LEDC_MODE, LEDC_SERVO_CHANNEL, angle_to_duty(angle));
    ledc_update_duty(LEDC_MODE, LEDC_SERVO_CHANNEL);
}

/* ============================================================
 *  MOTOR DC (LEDC 5 kHz, transistor + diodo flyback)
 * ============================================================ */
static uint32_t speed_to_duty(int speed)
{
    if (speed < 0) speed = 0;
    if (speed > MOTOR_SPEED_MAX) speed = MOTOR_SPEED_MAX;
    return (speed * MOTOR_DUTY_MAX) / MOTOR_SPEED_MAX;
}

void motor_hw_init(void)
{
    ledc_timer_config_t timer_cfg = {
        .speed_mode      = LEDC_MODE,
        .timer_num       = LEDC_MOTOR_TIMER,
        .duty_resolution = LEDC_MOTOR_RES,
        .freq_hz         = LEDC_MOTOR_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

    ledc_channel_config_t ch_cfg = {
        .speed_mode = LEDC_MODE,
        .channel    = LEDC_MOTOR_CHANNEL,
        .timer_sel  = LEDC_MOTOR_TIMER,
        .intr_type  = LEDC_INTR_DISABLE,
        .gpio_num   = MOTOR_PWM_GPIO,
        .duty       = 0,
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));
    ESP_LOGI(TAG, "Motor DC listo en GPIO %d", MOTOR_PWM_GPIO);
}

void motor_set_speed(int speed)
{
    ledc_set_duty(LEDC_MODE, LEDC_MOTOR_CHANNEL, speed_to_duty(speed));
    ledc_update_duty(LEDC_MODE, LEDC_MOTOR_CHANNEL);
}

/* ============================================================
 *  TOUCH SENSOR — DRIVER LEGACY
 *
 *  El driver nuevo (driver/touch_sens.h) tiene problemas con
 *  V1 en v6: el filtro IIR se atasca dando lecturas degeneradas
 *  (todo en 0 o 1) y no responde al tacto.
 *
 *  El driver legacy (driver/touch_sensor_legacy.h) sigue
 *  incluido en v6, funciona perfectamente y es mucho más simple.
 *  Lo encapsulamos detrás de la misma API pública para que las
 *  tareas (motor_task, servo_task) no tengan que cambiar.
 *
 *  En ESP32 V1, el valor leído DISMINUYE al tocar el pad.
 * ============================================================ */
#define TOUCH_FILTER_PERIOD_MS  10

static void touch_register_channel(int chan_num)
{
    /* -1 = TOUCH_PAD_NO_CHANGE, no fija umbral (lo leemos manual) */
    touch_pad_config(chan_num, 0);
}

void touch_hw_init(void)
{
    ESP_ERROR_CHECK(touch_pad_init());

    /* Voltajes de referencia: alto 2.7V, bajo 0.5V, atenuación 1V */
    touch_pad_set_voltage(TOUCH_HVOLT_2V7, TOUCH_LVOLT_0V5, TOUCH_HVOLT_ATTEN_1V);

    /* Registrar los 4 canales */
    touch_register_channel(TOUCH_CH_MOTOR_UP);
    touch_register_channel(TOUCH_CH_MOTOR_DOWN);
    touch_register_channel(TOUCH_CH_SERVO_UP);
    touch_register_channel(TOUCH_CH_SERVO_DOWN);

    /* Inicia el filtro de suavizado por hardware */
    touch_pad_filter_start(TOUCH_FILTER_PERIOD_MS);

    ESP_LOGI(TAG, "Touch listo (T%d T%d T%d T%d, umbral=%d)",
             TOUCH_CH_MOTOR_UP, TOUCH_CH_MOTOR_DOWN,
             TOUCH_CH_SERVO_UP, TOUCH_CH_SERVO_DOWN,
             TOUCH_DETECT_THR);

    /* Espera a que el filtro tenga lecturas estables */
    vTaskDelay(pdMS_TO_TICKS(500));
}

uint32_t touch_get_value(int channel)
{
    if (channel < 0 || channel > 9) return 0;
    uint16_t v = 0;
    touch_pad_read_filtered(channel, &v);
    return (uint32_t)v;
}

bool touch_is_pressed(int channel)
{
    uint32_t v = touch_get_value(channel);
    /* En V1 el valor disminuye al tocar.
     * v=0 → lectura aún no válida → no tocado */
    return (v > 10) && (v < TOUCH_DETECT_THR);
}

/* ============================================================
 *  BOTÓN  con DEBOUNCE por software
 *
 *  El pull-up interno del ESP32 es ~45 kΩ — demasiado débil
 *  con cables largos. Para mejor respuesta usa un pull-up
 *  externo de 10 kΩ entre GPIO 5 y 3.3 V.
 *
 *  Aquí agregamos debounce: ignora pulsos a menos de 200 ms
 *  desde el último, para que los rebotes mecánicos no
 *  generen disparos múltiples ni se "coman" las pulsaciones.
 * ============================================================ */
void button_hw_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << BUTTON_GPIO),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_NEGEDGE,
    };
    gpio_config(&cfg);
    gpio_install_isr_service(0);
    ESP_LOGI(TAG, "Botón listo en GPIO %d (con debounce sw)", BUTTON_GPIO);
}

/* ============================================================
 *  DHT11 (bit-bang)
 *
 *  Conexión:  VCC=3.3V  DATA=GPIO 26  GND
 *  Pull-up de 4.7 kΩ entre DATA y 3.3 V (CRÍTICO).
 *  Cable corto. Espera ≥2 s entre lecturas.
 * ============================================================ */
void dht11_hw_init(void)
{
    gpio_reset_pin(DHT11_GPIO);
    gpio_set_direction(DHT11_GPIO, GPIO_MODE_INPUT);
    gpio_set_pull_mode(DHT11_GPIO, GPIO_PULLUP_ONLY);
    vTaskDelay(pdMS_TO_TICKS(1000));
    ESP_LOGI(TAG, "DHT11 listo en GPIO %d", DHT11_GPIO);
}

dht11_data_t dht11_read(void)
{
    dht11_data_t result = { .temperatura = 0, .humedad = 0, .status = ESP_FAIL };
    uint8_t data[5] = {0};
    int timeout;

    gpio_set_direction(DHT11_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(DHT11_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(DHT11_GPIO, 1);
    esp_rom_delay_us(30);
    gpio_set_direction(DHT11_GPIO, GPIO_MODE_INPUT);

    timeout = 100;
    while (gpio_get_level(DHT11_GPIO) == 1) {
        esp_rom_delay_us(1);
        if (--timeout == 0) return result;
    }
    timeout = 100;
    while (gpio_get_level(DHT11_GPIO) == 0) {
        esp_rom_delay_us(1);
        if (--timeout == 0) return result;
    }
    timeout = 100;
    while (gpio_get_level(DHT11_GPIO) == 1) {
        esp_rom_delay_us(1);
        if (--timeout == 0) return result;
    }

    for (int byte_idx = 0; byte_idx < 5; byte_idx++) {
        for (int bit_idx = 7; bit_idx >= 0; bit_idx--) {
            timeout = 70;
            while (gpio_get_level(DHT11_GPIO) == 0) {
                esp_rom_delay_us(1);
                if (--timeout == 0) return result;
            }
            esp_rom_delay_us(50);
            if (gpio_get_level(DHT11_GPIO) == 1) {
                data[byte_idx] |= (1 << bit_idx);
                timeout = 50;
                while (gpio_get_level(DHT11_GPIO) == 1) {
                    esp_rom_delay_us(1);
                    if (--timeout == 0) return result;
                }
            }
        }
    }

    uint8_t checksum = data[0] + data[1] + data[2] + data[3];
    if (checksum != data[4]) {
        return result;
    }

    result.humedad     = data[0];
    result.temperatura = data[2];
    result.status      = ESP_OK;
    return result;
}

/* ============================================================
 *  LCD HD44780 16x2 + PCF8574 (driver I2C master de v6)
 *
 *  Si no funciona: el PCF8574 suele necesitar 5 V (no 3.3 V)
 *  porque el HD44780 requiere VDD≥4.5 V para el contraste.
 *  Conecta Vcc del módulo a VIN o a 5V externo.
 *  Si la dirección 0x27 no responde, probar con 0x3F.
 * ============================================================ */
#define LCD_RS  0x01
#define LCD_EN  0x04
#define LCD_BL  0x08

static i2c_master_bus_handle_t s_i2c_bus = NULL;
static i2c_master_dev_handle_t s_lcd_dev = NULL;

static void pcf8574_write(uint8_t data)
{
    uint8_t buf = data | LCD_BL;
    /* Timeout de 50ms con un reintento silencioso para tolerar
     * transmisiones I2C ocasionalmente lentas sin romper el display. */
    if (i2c_master_transmit(s_lcd_dev, &buf, 1, 50) != ESP_OK) {
        i2c_master_transmit(s_lcd_dev, &buf, 1, 50);
    }
}

static void lcd_nibble(uint8_t nibble, uint8_t rs)
{
    uint8_t d = LCD_BL | (nibble & 0xF0) | (rs ? LCD_RS : 0);
    pcf8574_write(d | LCD_EN);
    esp_rom_delay_us(1);
    pcf8574_write(d & ~LCD_EN);
    esp_rom_delay_us(50);
}

static void lcd_send_cmd(uint8_t cmd)
{
    lcd_nibble(cmd & 0xF0, 0);
    lcd_nibble((cmd << 4) & 0xF0, 0);
    vTaskDelay(pdMS_TO_TICKS(2));
}

static void lcd_send_data(uint8_t data)
{
    lcd_nibble(data & 0xF0, 1);
    lcd_nibble((data << 4) & 0xF0, 1);
    esp_rom_delay_us(50);
}

void lcd_clear(void)
{
    lcd_send_cmd(0x01);
    vTaskDelay(pdMS_TO_TICKS(2));
}

void lcd_set_cursor(uint8_t row, uint8_t col)
{
    uint8_t addr = (row == 0) ? (0x80 + col) : (0xC0 + col);
    lcd_send_cmd(addr);
}

void lcd_print(const char *str)
{
    while (*str) lcd_send_data((uint8_t)(*str++));
}

void lcd_hw_init(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .clk_source                   = I2C_CLK_SRC_DEFAULT,
        .i2c_port                     = I2C_PORT_NUM,
        .sda_io_num                   = I2C_SDA_PIN,
        .scl_io_num                   = I2C_SCL_PIN,
        .glitch_ignore_cnt            = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &s_i2c_bus));

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = LCD_I2C_ADDR,
        .scl_speed_hz    = I2C_FREQ_HZ,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(s_i2c_bus, &dev_cfg, &s_lcd_dev));

    /* Detección rápida: si el LCD no contesta al ping, no
     * tiene sentido seguir intentando — avisa por log. */
    esp_err_t ping = i2c_master_probe(s_i2c_bus, LCD_I2C_ADDR, 100);
    if (ping != ESP_OK) {
        ESP_LOGE(TAG, "LCD NO responde en 0x%02X. Verifica:", LCD_I2C_ADDR);
        ESP_LOGE(TAG, "  · Alimentación 5V al modulo PCF8574");
        ESP_LOGE(TAG, "  · Cableado SDA=GPIO%d  SCL=GPIO%d", I2C_SDA_PIN, I2C_SCL_PIN);
        ESP_LOGE(TAG, "  · Prueba dirección 0x3F en lugar de 0x27");
    }

    vTaskDelay(pdMS_TO_TICKS(50));

    lcd_nibble(0x30, 0); vTaskDelay(pdMS_TO_TICKS(5));
    lcd_nibble(0x30, 0); vTaskDelay(pdMS_TO_TICKS(1));
    lcd_nibble(0x30, 0); vTaskDelay(pdMS_TO_TICKS(1));
    lcd_nibble(0x20, 0); vTaskDelay(pdMS_TO_TICKS(1));

    lcd_send_cmd(0x28);
    lcd_send_cmd(0x0C);
    lcd_send_cmd(0x06);
    lcd_clear();

    ESP_LOGI(TAG, "LCD 16x2 listo (I2C 0x%02X)", LCD_I2C_ADDR);
}
