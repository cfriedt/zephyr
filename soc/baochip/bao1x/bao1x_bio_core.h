/*
 * Copyright (c) 2026 Baochip contributors
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief The FIFOs of the bao1x BIO cores, as a BIO core uses them
 *
 * A BIO core has its I/O in the registers x16 to x31. The compiler does not know these
 * registers, as the ABI of a BIO core is ilp32e, so the instructions that use them are
 * spelled out here.
 */

#ifndef ZEPHYR_SOC_BAOCHIP_BAO1X_BAO1X_BIO_CORE_H_
#define ZEPHYR_SOC_BAOCHIP_BAO1X_BAO1X_BIO_CORE_H_

#include <stdint.h>

#include <zephyr/toolchain.h>

/** Number of FIFOs, which the four BIO cores and the vex core share */
#define BAO1X_BIO_CORE_NUM_FIFOS 4U

/**
 * @brief Take a word from a FIFO
 *
 * The core stops until the FIFO has a word.
 *
 * @param fifo FIFO, from 0 to 3
 *
 * @return The word
 */
static ALWAYS_INLINE uint32_t bao1x_bio_core_fifo_get(uint8_t fifo)
{
	register uint32_t a0 __asm__("a0");

	/* mv a0, x16 and so on to x19 */
	switch (fifo) {
	case 0:
		__asm__ volatile(".4byte 0x00080513" : "=r" (a0));
		break;
	case 1:
		__asm__ volatile(".4byte 0x00088513" : "=r" (a0));
		break;
	case 2:
		__asm__ volatile(".4byte 0x00090513" : "=r" (a0));
		break;
	default:
		__asm__ volatile(".4byte 0x00098513" : "=r" (a0));
		break;
	}

	return a0;
}

/**
 * @brief Put a word into a FIFO
 *
 * The core stops until the FIFO has room.
 *
 * @param fifo FIFO, from 0 to 3
 * @param val The word
 */
static ALWAYS_INLINE void bao1x_bio_core_fifo_put(uint8_t fifo, uint32_t val)
{
	register uint32_t a0 __asm__("a0") = val;

	/* mv x16, a0 and so on to x19 */
	switch (fifo) {
	case 0:
		__asm__ volatile(".4byte 0x00050813" : : "r" (a0));
		break;
	case 1:
		__asm__ volatile(".4byte 0x00050893" : : "r" (a0));
		break;
	case 2:
		__asm__ volatile(".4byte 0x00050913" : : "r" (a0));
		break;
	default:
		__asm__ volatile(".4byte 0x00050993" : : "r" (a0));
		break;
	}
}

#endif /* ZEPHYR_SOC_BAOCHIP_BAO1X_BAO1X_BIO_CORE_H_ */
