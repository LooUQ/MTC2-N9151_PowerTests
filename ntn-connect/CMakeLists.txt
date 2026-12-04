# Copyright (c) 2026 LooUQ, Inc.
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(ntn_connect)

# Code shared by every power test
set(POWERTEST_COMMON ${CMAKE_CURRENT_SOURCE_DIR}/../common)

target_sources(app PRIVATE
  src/main.c
  ${POWERTEST_COMMON}/powertest_marker.c
  ${POWERTEST_COMMON}/powertest_modem.c
  ${POWERTEST_COMMON}/powertest_lte.c
  ${POWERTEST_COMMON}/powertest_ntn.c
)
target_include_directories(app PRIVATE ${POWERTEST_COMMON})
