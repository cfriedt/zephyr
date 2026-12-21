# Copyright (c) 2026 Baochip contributors
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(bao1x_bio_mbox)

# Sysbuild builds the image of the BIO core before this one
set(bio_core_bin ${APPLICATION_BINARY_DIR}/../bio_core/zephyr/zephyr.bin)
set(gen_dir ${ZEPHYR_BINARY_DIR}/include/generated)

# The image does not exist yet when this one is configured, so the rule to
# convert it is spelled out here.
add_custom_command(
  OUTPUT ${gen_dir}/bio_core.inc
  COMMAND ${PYTHON_EXECUTABLE} ${ZEPHYR_BASE}/scripts/build/file2hex.py
          --file ${bio_core_bin} > ${gen_dir}/bio_core.inc
  DEPENDS ${bio_core_bin}
)
add_custom_target(bio_core_inc DEPENDS ${gen_dir}/bio_core.inc)
add_dependencies(app bio_core_inc)

target_sources(app PRIVATE src/main.c)
