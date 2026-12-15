/*
 * SPDX-License-Identifier: Apache-2.0
 * The panel setup below follows Espressif's M5Stack Tab5 BSP (esp-bsp,
 * bsp/m5stack_tab5/src/bsp_display.c, Apache-2.0); disp_init_data_ili9881c.h
 * is its ILI9881C init table, unchanged. Taken from
 * espressif/pr818-ab/boards/tab5/hw_init/lcd/lcd_init_mipi_dsi.c in this
 * repository, which ran on a Tab5, without esp_lvgl_adapter.
 * Part of ppa-alternative: https://github.com/youkorr/ppa-alternative-
 *
 * An M5Stack Tab5 with the ILI9881C panel (the first Tab5; ESPHome's model
 * M5Stack-Tab5), 720x1280, two DSI lanes. Its reset and power line is pin 4
 * of the PI4IOE5V6408 at 0x43 on I2C (SDA GPIO31, SCL GPIO32); the backlight
 * is GPIO22.
 */
#include "tab5_lcd.h"

#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_io_expander_pi4ioe5v6408.h"
#include "esp_lcd_ili9881c.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_ldo_regulator.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "disp_init_data_ili9881c.h"

static const char *TAG = "tab5_lcd";

#define TAB5_LDO_MIPI_CHAN 3
#define TAB5_LDO_MIPI_VOLTAGE_MV 2500
#define TAB5_I2C_SDA 31
#define TAB5_I2C_SCL 32
#define TAB5_LCD_RESET_PIN IO_EXPANDER_PIN_NUM_4
#define TAB5_BACKLIGHT_GPIO 22
#define TAB5_DSI_LANES 2
#define TAB5_DSI_LANE_MBPS 1000

static esp_err_t backlight_on(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    const ledc_channel_config_t channel = {
        .gpio_num = TAB5_BACKLIGHT_GPIO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_1,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = 1023,
        .hpoint = 0,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "backlight timer");
    return ledc_channel_config(&channel);
}

esp_err_t tab5_lcd_init(uint32_t num_fbs, esp_lcd_panel_handle_t *panel)
{
    i2c_master_bus_handle_t i2c;
    const i2c_master_bus_config_t i2c_config = {
        .i2c_port = -1,
        .sda_io_num = TAB5_I2C_SDA,
        .scl_io_num = TAB5_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .flags.enable_internal_pullup = true,
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&i2c_config, &i2c), TAG, "I2C");

    esp_io_expander_handle_t expander;
    ESP_RETURN_ON_ERROR(esp_io_expander_new_i2c_pi4ioe5v6408(i2c, ESP_IO_EXPANDER_I2C_PI4IOE5V6408_ADDRESS_LOW,
                                                             &expander), TAG, "IO expander");

    /* Reset the panel through the IO expander, as ESPHome's M5Stack-Tab5 does.
     * The PI4IOE5V6408 starts with every output high-impedance and pulled
     * down, so a level written alone never reaches the pin and the panel stays
     * held in reset: the output has to be switched on (push-pull) as well. */
    ESP_RETURN_ON_ERROR(esp_io_expander_set_dir(expander, TAB5_LCD_RESET_PIN, IO_EXPANDER_OUTPUT), TAG, "reset dir");
    ESP_RETURN_ON_ERROR(esp_io_expander_set_level(expander, TAB5_LCD_RESET_PIN, 0), TAG, "reset low");
    ESP_RETURN_ON_ERROR(esp_io_expander_set_output_mode(expander, TAB5_LCD_RESET_PIN, IO_EXPANDER_OUTPUT_MODE_PUSH_PULL),
                        TAG, "reset push-pull");
    vTaskDelay(pdMS_TO_TICKS(20));
    ESP_RETURN_ON_ERROR(esp_io_expander_set_level(expander, TAB5_LCD_RESET_PIN, 1), TAG, "reset high");
    vTaskDelay(pdMS_TO_TICKS(120));

    esp_ldo_channel_handle_t ldo;
    const esp_ldo_channel_config_t ldo_config = {
        .chan_id = TAB5_LDO_MIPI_CHAN,
        .voltage_mv = TAB5_LDO_MIPI_VOLTAGE_MV,
    };
    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&ldo_config, &ldo), TAG, "MIPI PHY LDO");

    esp_lcd_dsi_bus_handle_t bus;
    const esp_lcd_dsi_bus_config_t bus_config = {
        .bus_id = 0,
        .num_data_lanes = TAB5_DSI_LANES,
        .phy_clk_src = 0,
        .lane_bit_rate_mbps = TAB5_DSI_LANE_MBPS,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&bus_config, &bus), TAG, "DSI bus");

    esp_lcd_panel_io_handle_t io;
    const esp_lcd_dbi_io_config_t dbi_config = {
        .virtual_channel = 0,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(bus, &dbi_config, &io), TAG, "DBI IO");

    esp_lcd_dpi_panel_config_t dpi_config = {
        .virtual_channel = 0,
        .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,
        .dpi_clock_freq_mhz = 60,
        .in_color_format = LCD_COLOR_FMT_RGB565,
        .num_fbs = num_fbs,
        .video_timing = {
            .h_size = TAB5_LCD_H_RES,
            .v_size = TAB5_LCD_V_RES,
            .hsync_back_porch = 140,
            .hsync_pulse_width = 40,
            .hsync_front_porch = 40,
            .vsync_back_porch = 20,
            .vsync_pulse_width = 4,
            .vsync_front_porch = 20,
        },
    };
    const ili9881c_vendor_config_t vendor_config = {
        .init_cmds = disp_init_data_ili9881c,
        .init_cmds_size = sizeof(disp_init_data_ili9881c) / sizeof(disp_init_data_ili9881c[0]),
        .mipi_config = {
            .dsi_bus = bus,
            .dpi_config = &dpi_config,
            .lane_num = TAB5_DSI_LANES,
        },
    };
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = -1,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = (void *)&vendor_config,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_ili9881c(io, &panel_config, panel), TAG, "ILI9881C");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(*panel), TAG, "panel reset");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(*panel), TAG, "panel init");
    (void)esp_lcd_panel_disp_on_off(*panel, true);
    return backlight_on();
}
