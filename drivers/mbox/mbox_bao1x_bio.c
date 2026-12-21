/*
 * Copyright (c) 2026 Baochip contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#define DT_DRV_COMPAT baochip_bao1x_bio_mbox

#include <errno.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/drivers/mbox.h>
#include <zephyr/drivers/misc/bao1x_bio/bao1x_bio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#define MBOX_BAO1X_BIO_POLL_PERIOD K_MSEC(CONFIG_MBOX_BAO1X_BIO_POLL_PERIOD_MS)

struct mbox_bao1x_bio_config {
	const struct device *bio;
};

struct mbox_bao1x_bio_data {
	const struct device *dev;
	struct k_work_delayable poll;
	struct k_spinlock lock;
	mbox_callback_t cb[BAO1X_BIO_NUM_FIFOS];
	void *user_data[BAO1X_BIO_NUM_FIFOS];
	atomic_t enabled;
};

static int mbox_bao1x_bio_send(const struct device *dev, mbox_channel_id_t channel_id,
			       const struct mbox_msg *msg)
{
	const struct mbox_bao1x_bio_config *cfg = dev->config;
	uint32_t word = 0;

	if (channel_id >= BAO1X_BIO_NUM_FIFOS) {
		return -EINVAL;
	}

	/* A signal without data is a word of zero */
	if (msg != NULL) {
		if (msg->size != sizeof(word)) {
			return -EMSGSIZE;
		}

		memcpy(&word, msg->data, sizeof(word));
	}

	if (bao1x_bio_fifo_put(cfg->bio, channel_id, word) != 0) {
		return -EBUSY;
	}

	return 0;
}

static int mbox_bao1x_bio_register_callback(const struct device *dev,
					    mbox_channel_id_t channel_id, mbox_callback_t cb,
					    void *user_data)
{
	struct mbox_bao1x_bio_data *data = dev->data;
	k_spinlock_key_t key;

	if (channel_id >= BAO1X_BIO_NUM_FIFOS) {
		return -EINVAL;
	}

	key = k_spin_lock(&data->lock);
	data->cb[channel_id] = cb;
	data->user_data[channel_id] = user_data;
	k_spin_unlock(&data->lock, key);

	return 0;
}

static int mbox_bao1x_bio_mtu_get(const struct device *dev)
{
	ARG_UNUSED(dev);

	return sizeof(uint32_t);
}

static uint32_t mbox_bao1x_bio_max_channels_get(const struct device *dev)
{
	ARG_UNUSED(dev);

	return BAO1X_BIO_NUM_FIFOS;
}

static int mbox_bao1x_bio_set_enabled(const struct device *dev, mbox_channel_id_t channel_id,
				      bool enabled)
{
	struct mbox_bao1x_bio_data *data = dev->data;

	if (channel_id >= BAO1X_BIO_NUM_FIFOS) {
		return -EINVAL;
	}

	if (enabled) {
		if (atomic_test_and_set_bit(&data->enabled, channel_id)) {
			return -EALREADY;
		}

		(void)k_work_schedule(&data->poll, K_NO_WAIT);
	} else if (!atomic_test_and_clear_bit(&data->enabled, channel_id)) {
		return -EALREADY;
	}

	return 0;
}

static void mbox_bao1x_bio_poll(struct k_work *work)
{
	struct k_work_delayable *dwork = k_work_delayable_from_work(work);
	struct mbox_bao1x_bio_data *data = CONTAINER_OF(dwork, struct mbox_bao1x_bio_data, poll);
	const struct mbox_bao1x_bio_config *cfg = data->dev->config;

	for (mbox_channel_id_t ch = 0; ch < BAO1X_BIO_NUM_FIFOS; ch++) {
		uint32_t word;

		while (atomic_test_bit(&data->enabled, ch) &&
		       (bao1x_bio_fifo_get(cfg->bio, ch, &word) == 0)) {
			struct mbox_msg msg = {
				.data = &word,
				.size = sizeof(word),
			};
			k_spinlock_key_t key = k_spin_lock(&data->lock);
			mbox_callback_t cb = data->cb[ch];
			void *user_data = data->user_data[ch];

			k_spin_unlock(&data->lock, key);

			if (cb != NULL) {
				cb(data->dev, ch, user_data, &msg);
			}
		}
	}

	if (atomic_get(&data->enabled) != 0) {
		(void)k_work_schedule(&data->poll, MBOX_BAO1X_BIO_POLL_PERIOD);
	}
}

static DEVICE_API(mbox, mbox_bao1x_bio_driver_api) = {
	.send = mbox_bao1x_bio_send,
	.register_callback = mbox_bao1x_bio_register_callback,
	.mtu_get = mbox_bao1x_bio_mtu_get,
	.max_channels_get = mbox_bao1x_bio_max_channels_get,
	.set_enabled = mbox_bao1x_bio_set_enabled,
};

static int mbox_bao1x_bio_init(const struct device *dev)
{
	const struct mbox_bao1x_bio_config *cfg = dev->config;
	struct mbox_bao1x_bio_data *data = dev->data;

	if (!device_is_ready(cfg->bio)) {
		return -ENODEV;
	}

	data->dev = dev;
	k_work_init_delayable(&data->poll, mbox_bao1x_bio_poll);

	return 0;
}

#define MBOX_BAO1X_BIO_INIT(n)                                                             \
	static struct mbox_bao1x_bio_data mbox_bao1x_bio_data_##n;                         \
                                                                                           \
	static const struct mbox_bao1x_bio_config mbox_bao1x_bio_cfg_##n = {               \
		.bio = DEVICE_DT_GET(DT_INST_PARENT(n)),                                   \
	};                                                                                 \
                                                                                           \
	DEVICE_DT_INST_DEFINE(n, mbox_bao1x_bio_init, NULL, &mbox_bao1x_bio_data_##n,      \
			      &mbox_bao1x_bio_cfg_##n, POST_KERNEL,                        \
			      CONFIG_MBOX_INIT_PRIORITY, &mbox_bao1x_bio_driver_api);

DT_INST_FOREACH_STATUS_OKAY(MBOX_BAO1X_BIO_INIT)
