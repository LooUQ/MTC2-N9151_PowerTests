# Copyright (c) 2026 LooUQ, Inc.
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

# Code shared by every power test
set(POWERTEST_COMMON ${CMAKE_CURRENT_SOURCE_DIR}/../common)

# TagoIO hash/serial, kept out of git. See common/secrets.conf.example.
if(EXISTS ${POWERTEST_COMMON}/secrets.conf)
  list(APPEND EXTRA_CONF_FILE ${POWERTEST_COMMON}/secrets.conf)
else()
  message(WARNING "common/secrets.conf not found: TagoIO hash/serial are empty "
                  "and the test will stop before the marker. Copy "
                  "common/secrets.conf.example to common/secrets.conf.")
endif()

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(ntn_sendrecv)

target_sources(app PRIVATE
  src/main.c
  ${POWERTEST_COMMON}/powertest_marker.c
  ${POWERTEST_COMMON}/powertest_modem.c
  ${POWERTEST_COMMON}/powertest_lte.c
  ${POWERTEST_COMMON}/powertest_ntn.c
  ${POWERTEST_COMMON}/powertest_tip.c
)
target_include_directories(app PRIVATE ${POWERTEST_COMMON})
