# SPDX-License-Identifier: MIT
# Standalone renderer extracted from ESPHome PR #23340, commit b6dd6cd.
# Video helpers are deliberately not part of this candidate.
idf_build_get_property(build_components BUILD_COMPONENTS)
if("lvgl" IN_LIST build_components)
    set(lvgl_name lvgl)
else()
    set(lvgl_name lvgl__lvgl)
endif()
set(priv_requires esp_timer esp_mm esp_hw_support esp_rom heap)
if(IDF_VERSION_MAJOR GREATER_EQUAL 6)
    list(APPEND priv_requires esp_driver_dma)
endif()
idf_component_register(
    SRCS "src/lv_draw_ortho.c" "src/lv_draw_ortho_ppa.c"
    INCLUDE_DIRS "src"
    REQUIRES ${lvgl_name} esp_driver_ppa
    PRIV_REQUIRES ${priv_requires}
)
