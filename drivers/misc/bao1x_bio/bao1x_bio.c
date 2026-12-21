/*
 * Copyright (c) 2026 Baochip contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#define DT_DRV_COMPAT baochip_bao1x_bio

#include <errno.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/drivers/misc/bao1x_bio/bao1x_bio.h>
#include <zephyr/spinlock.h>
#include <zephyr/sys/minmax.h>
#include <zephyr/sys/device_mmio.h>
#include <zephyr/sys/sys_io.h>
#include <zephyr/sys/util.h>

/* Enable in bits 3:0, and restart and clock divider restart, which clear themselves, above */
#define BIO_CTRL                 0x00
#define BIO_CTRL_EN_MASK         GENMASK(3, 0)
#define BIO_CTRL_RESTART_SHIFT   4
#define BIO_CTRL_CLKDIV_RS_SHIFT 8

/* Number of words in each FIFO, four bits per FIFO */
#define BIO_FLEVEL            0x0c
#define BIO_FLEVEL_OF(val, n) (((val) >> (4U * (n))) & 0xfU)

/* A write puts a word into FIFO n */
#define BIO_TXF(n) (0x10 + 4U * (n))

/* A read takes a word from FIFO n */
#define BIO_RXF(n) (0x20 + 4U * (n))

#define BIO_CORES_MASK BIT_MASK(BAO1X_BIO_NUM_CORES)

struct bao1x_bio_config {
	DEVICE_MMIO_NAMED_ROM(ctrl);
	DEVICE_MMIO_NAMED_ROM(ram);
};

struct bao1x_bio_data {
	DEVICE_MMIO_NAMED_RAM(ctrl);
	DEVICE_MMIO_NAMED_RAM(ram);
	struct k_spinlock lock;
};

#define DEV_CFG(dev)  ((const struct bao1x_bio_config *)(dev)->config)
#define DEV_DATA(dev) ((struct bao1x_bio_data *)(dev)->data)

static mm_reg_t bio_ram(const struct device *dev, uint8_t core)
{
	return DEVICE_MMIO_NAMED_GET(dev, ram) + core * BAO1X_BIO_RAM_SIZE;
}

static bool bio_cores_valid(uint8_t cores)
{
	return (cores != 0U) && ((cores & ~BIO_CORES_MASK) == 0U);
}

int bao1x_bio_stop(const struct device *dev, uint8_t cores)
{
	struct bao1x_bio_data *data = dev->data;
	mm_reg_t ctrl = DEVICE_MMIO_NAMED_GET(dev, ctrl) + BIO_CTRL;
	k_spinlock_key_t key;

	if (!bio_cores_valid(cores)) {
		return -EINVAL;
	}

	key = k_spin_lock(&data->lock);
	sys_write32(sys_read32(ctrl) & BIO_CTRL_EN_MASK & ~cores, ctrl);
	k_spin_unlock(&data->lock, key);

	return 0;
}

int bao1x_bio_start(const struct device *dev, uint8_t cores)
{
	struct bao1x_bio_data *data = dev->data;
	mm_reg_t ctrl = DEVICE_MMIO_NAMED_GET(dev, ctrl) + BIO_CTRL;
	k_spinlock_key_t key;
	uint32_t val;

	if (!bio_cores_valid(cores)) {
		return -EINVAL;
	}

	key = k_spin_lock(&data->lock);
	val = (sys_read32(ctrl) & BIO_CTRL_EN_MASK) | cores;
	val |= ((uint32_t)cores << BIO_CTRL_RESTART_SHIFT) |
	       ((uint32_t)cores << BIO_CTRL_CLKDIV_RS_SHIFT);
	sys_write32(val, ctrl);
	k_spin_unlock(&data->lock, key);

	return 0;
}

int bao1x_bio_load(const struct device *dev, uint8_t core, const void *image, size_t len)
{
	mm_reg_t ram;
	int ret;

	if ((core >= BAO1X_BIO_NUM_CORES) || (len > BAO1X_BIO_RAM_SIZE)) {
		return -EINVAL;
	}

	ret = bao1x_bio_stop(dev, BIT(core));
	if (ret != 0) {
		return ret;
	}

	ram = bio_ram(dev, core);

	/* The RAM takes whole words only */
	for (size_t off = 0; off < BAO1X_BIO_RAM_SIZE; off += sizeof(uint32_t)) {
		uint32_t word = 0;

		if (off < len) {
			memcpy(&word, (const uint8_t *)image + off,
			       min(len - off, sizeof(word)));
		}

		sys_write32(word, ram + off);
	}

	return 0;
}

int bao1x_bio_read(const struct device *dev, uint8_t core, size_t offset, void *buf, size_t len)
{
	mm_reg_t ram;
	uint8_t *out = buf;

	if ((core >= BAO1X_BIO_NUM_CORES) || (offset > BAO1X_BIO_RAM_SIZE) ||
	    (len > BAO1X_BIO_RAM_SIZE - offset)) {
		return -EINVAL;
	}

	ram = bio_ram(dev, core);

	while (len > 0) {
		uint32_t word = sys_read32(ram + ROUND_DOWN(offset, sizeof(word)));
		size_t skip = offset % sizeof(word);
		size_t n = min(len, sizeof(word) - skip);

		memcpy(out, (const uint8_t *)&word + skip, n);
		out += n;
		offset += n;
		len -= n;
	}

	return 0;
}

int bao1x_bio_fifo_put(const struct device *dev, uint8_t fifo, uint32_t val)
{
	struct bao1x_bio_data *data = dev->data;
	mm_reg_t base = DEVICE_MMIO_NAMED_GET(dev, ctrl);
	k_spinlock_key_t key;
	int ret = 0;

	if (fifo >= BAO1X_BIO_NUM_FIFOS) {
		return -EINVAL;
	}

	key = k_spin_lock(&data->lock);
	if (BIO_FLEVEL_OF(sys_read32(base + BIO_FLEVEL), fifo) >= BAO1X_BIO_FIFO_DEPTH) {
		ret = -EAGAIN;
	} else {
		sys_write32(val, base + BIO_TXF(fifo));
	}
	k_spin_unlock(&data->lock, key);

	return ret;
}

int bao1x_bio_fifo_get(const struct device *dev, uint8_t fifo, uint32_t *val)
{
	struct bao1x_bio_data *data = dev->data;
	mm_reg_t base = DEVICE_MMIO_NAMED_GET(dev, ctrl);
	k_spinlock_key_t key;
	int ret = 0;

	if (fifo >= BAO1X_BIO_NUM_FIFOS) {
		return -EINVAL;
	}

	key = k_spin_lock(&data->lock);
	if (BIO_FLEVEL_OF(sys_read32(base + BIO_FLEVEL), fifo) == 0U) {
		ret = -EAGAIN;
	} else {
		*val = sys_read32(base + BIO_RXF(fifo));
	}
	k_spin_unlock(&data->lock, key);

	return ret;
}

static int bao1x_bio_init(const struct device *dev)
{
	DEVICE_MMIO_NAMED_MAP(dev, ctrl, K_MEM_CACHE_NONE);
	DEVICE_MMIO_NAMED_MAP(dev, ram, K_MEM_CACHE_NONE);

	return bao1x_bio_stop(dev, BIO_CORES_MASK);
}

#define BAO1X_BIO_INIT(n)                                                                  \
	static struct bao1x_bio_data bao1x_bio_data_##n;                                   \
                                                                                           \
	static const struct bao1x_bio_config bao1x_bio_cfg_##n = {                         \
		DEVICE_MMIO_NAMED_ROM_INIT_BY_NAME(ctrl, DT_DRV_INST(n)),                  \
		DEVICE_MMIO_NAMED_ROM_INIT_BY_NAME(ram, DT_DRV_INST(n)),                   \
	};                                                                                 \
                                                                                           \
	DEVICE_DT_INST_DEFINE(n, bao1x_bio_init, NULL, &bao1x_bio_data_##n,                \
			      &bao1x_bio_cfg_##n, POST_KERNEL,                             \
			      CONFIG_KERNEL_INIT_PRIORITY_OBJECTS, NULL);

DT_INST_FOREACH_STATUS_OKAY(BAO1X_BIO_INIT)
