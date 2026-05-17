idf_component_register(
    SRCS "main.c"
         "drivers/hardware_init.c"
         "tasks/motor_task.c"
         "tasks/servo_task.c"
         "tasks/display_task.c"
         "tasks/sensors_task.c"
    INCLUDE_DIRS "."
                 "drivers"
                 "tasks"
    REQUIRES driver
             esp_driver_touch_sens
             esp_driver_i2c
             esp_driver_ledc
             esp_driver_gpio
             esp_timer
)
