/*
 * Copyright (c) 2026 Baochip contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdint.h>

#include <bao1x_bio_core.h>

/* FIFO that the vex core sends on, and the one that it receives on */
#define FIFO_IN  0
#define FIFO_OUT 1

int main(void)
{
	while (true) {
		bao1x_bio_core_fifo_put(FIFO_OUT, bao1x_bio_core_fifo_get(FIFO_IN) + 1U);
	}

	return 0;
}
