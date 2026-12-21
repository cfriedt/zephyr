/*
 * Copyright (c) 2026 Baochip contributors
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Control of the Baochip bao1x BIO cores from the vex core
 */

#ifndef ZEPHYR_INCLUDE_DRIVERS_MISC_BAO1X_BIO_BAO1X_BIO_H_
#define ZEPHYR_INCLUDE_DRIVERS_MISC_BAO1X_BIO_BAO1X_BIO_H_

#include <stddef.h>
#include <stdint.h>

#include <zephyr/device.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Number of BIO cores */
#define BAO1X_BIO_NUM_CORES 4U

/** Size of the RAM of one BIO core, in bytes */
#define BAO1X_BIO_RAM_SIZE 4096U

/** Number of FIFOs, which the BIO cores and the vex core share */
#define BAO1X_BIO_NUM_FIFOS 4U

/** Number of words that a FIFO holds */
#define BAO1X_BIO_FIFO_DEPTH 8U

/**
 * @brief Load an image into the RAM of a BIO core
 *
 * Stops the core, copies the image to the start of its RAM, where the core starts
 * executing, and clears the rest of the RAM.
 *
 * @param dev BIO device
 * @param core Core, from 0
 * @param image Image
 * @param len Size of the image in bytes
 *
 * @retval 0 Success
 * @retval -EINVAL No such core, or the image does not fit in the RAM of a core
 */
int bao1x_bio_load(const struct device *dev, uint8_t core, const void *image, size_t len);

/**
 * @brief Start BIO cores from the start of their RAM
 *
 * Cores started by one call have their clock dividers in step.
 *
 * @param dev BIO device
 * @param cores Bit mask of the cores, bit 0 being core 0
 *
 * @retval 0 Success
 * @retval -EINVAL The mask is empty or names a core that does not exist
 */
int bao1x_bio_start(const struct device *dev, uint8_t cores);

/**
 * @brief Stop BIO cores
 *
 * @param dev BIO device
 * @param cores Bit mask of the cores, bit 0 being core 0
 *
 * @retval 0 Success
 * @retval -EINVAL The mask is empty or names a core that does not exist
 */
int bao1x_bio_stop(const struct device *dev, uint8_t cores);

/**
 * @brief Read from the RAM of a BIO core
 *
 * @param dev BIO device
 * @param core Core, from 0
 * @param offset Offset into the RAM of the core, in bytes
 * @param buf Where to store the bytes
 * @param len Number of bytes to read
 *
 * @retval 0 Success
 * @retval -EINVAL No such core, or the range is not within the RAM of a core
 */
int bao1x_bio_read(const struct device *dev, uint8_t core, size_t offset, void *buf, size_t len);

/**
 * @brief Put a word into a FIFO
 *
 * Any BIO core, and the vex core itself, can take the word out again.
 *
 * @param dev BIO device
 * @param fifo FIFO, from 0
 * @param val The word
 *
 * @retval 0 Success
 * @retval -EINVAL No such FIFO
 * @retval -EAGAIN The FIFO is full
 */
int bao1x_bio_fifo_put(const struct device *dev, uint8_t fifo, uint32_t val);

/**
 * @brief Take a word from a FIFO
 *
 * @param dev BIO device
 * @param fifo FIFO, from 0
 * @param val Where to store the word
 *
 * @retval 0 Success
 * @retval -EINVAL No such FIFO
 * @retval -EAGAIN The FIFO is empty
 */
int bao1x_bio_fifo_get(const struct device *dev, uint8_t fifo, uint32_t *val);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_INCLUDE_DRIVERS_MISC_BAO1X_BIO_BAO1X_BIO_H_ */
