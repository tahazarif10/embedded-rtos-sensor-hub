# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(telemetry_transport_tests)

target_include_directories(app PRIVATE ../../include)

target_sources(app PRIVATE
  src/main.c
  ../../src/telemetry_frame.c
  ../../src/telemetry_transport.c
)
