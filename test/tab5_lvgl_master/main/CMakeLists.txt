idf_component_register(
    SRCS "main.c" "tab5_lcd.c"
    INCLUDE_DIRS "."
    REQUIRES esp_lcd esp_timer esp_driver_i2c esp_driver_ledc esp_hw_support lv_draw_ortho
)
