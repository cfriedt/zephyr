# Copyright (c) 2026 Baochip contributors
# SPDX-License-Identifier: Apache-2.0

if(CONFIG_SOC_BAO1X_VEX)
  zephyr_sources(
    ${ZEPHYR_BASE}/soc/common/riscv-privileged/soc_irq.S
    ${ZEPHYR_BASE}/soc/common/riscv-privileged/vector.S
  )
endif()

zephyr_sources_ifdef(CONFIG_SOC_BAO1X_BIO bio_start.S bio_soc.c)
zephyr_include_directories(.)

set(SOC_LINKER_SCRIPT ${ZEPHYR_BASE}/include/zephyr/arch/riscv/common/linker.ld CACHE INTERNAL "")
