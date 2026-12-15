# SPDX-License-Identifier: MIT
# Copyright (c) 2026 youkorr
# Part of ppa-alternative: https://github.com/youkorr/ppa-alternative-
#
# The registry component's sources, compiled as they are, without its
# manifest: that one asks the registry for LVGL 9.5 or 9.6, and this test
# takes LVGL master from git (main/idf_component.yml).
set(src "${CMAKE_CURRENT_LIST_DIR}/../../../../registry/lv_draw_ortho/src")
set(priv_requires esp_timer esp_mm esp_hw_support esp_rom heap)
if(IDF_VERSION_MAJOR GREATER_EQUAL 6)
    list(APPEND priv_requires esp_driver_dma)
endif()
idf_component_register(
    SRCS "${src}/lv_draw_ortho.c" "${src}/lv_draw_ortho_ppa.c"
    INCLUDE_DIRS "${src}"
    REQUIRES lvgl__lvgl esp_driver_ppa
    PRIV_REQUIRES ${priv_requires}
)
