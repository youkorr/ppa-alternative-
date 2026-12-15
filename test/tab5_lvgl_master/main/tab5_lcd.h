/*
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 youkorr
 * Part of ppa-alternative: https://github.com/youkorr/ppa-alternative-
 */
#pragma once

#include <stdint.h>

#include "esp_err.h"
#include "esp_lcd_types.h"

/* The ILI9881C panel of the first M5Stack Tab5: portrait, as it is wired. */
#define TAB5_LCD_H_RES 720
#define TAB5_LCD_V_RES 1280

/* Powers the panel, takes it out of reset, starts it with `num_fbs` frame
 * buffers of its own in PSRAM, and turns the backlight on. */
esp_err_t tab5_lcd_init(uint32_t num_fbs, esp_lcd_panel_handle_t *panel);
