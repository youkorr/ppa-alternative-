# SPDX-License-Identifier: MIT
# Copyright (c) 2026 youkorr
# Part of ppa-alternative: https://github.com/youkorr/ppa-alternative-
#
# lv_draw_ortho on LVGL master (LVGL 10, unreleased) on an M5Stack Tab5:
# what the port in registry/lv_draw_ortho does on the board, before LVGL 10
# reaches ESPHome. Built by .github/workflows/tab5-lvgl-master.yml.
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(tab5_lvgl_master)
