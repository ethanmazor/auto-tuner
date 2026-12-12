idf_component_register(SRCS "motor.c" "ui_task.c" "display.c" "buttons.c" "shared.c" "fonts.c" "serial.c" "stream.c" "app_main.c" "audio.c" "tuner_task.c"
                       INCLUDE_DIRS "."
                       REQUIRES tuner_core esp_adc esp_driver_gpio esp_driver_ledc esp_driver_pcnt
                                esp_driver_spi esp_lcd
                                esp_driver_usb_serial_jtag vfs)
