/*
 * Copyright (c) 2026 Baochip contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdint.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/mbox.h>
#include <zephyr/drivers/misc/bao1x_bio/bao1x_bio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

/* The BIO core takes words from FIFO 0 and answers on FIFO 1 */
#define CHANNEL_TX 0
#define CHANNEL_RX 1

#define NUM_WORDS 4U

static void received(const struct device *dev, mbox_channel_id_t channel_id, void *user_data,
		     struct mbox_msg *msg)
{
	struct k_msgq *answers = user_data;
	uint32_t word;

	ARG_UNUSED(dev);
	ARG_UNUSED(channel_id);

	memcpy(&word, msg->data, sizeof(word));
	(void)k_msgq_put(answers, &word, K_NO_WAIT);
}

int main(void)
{
	static const uint8_t bio_core_image[] = {
#include <bio_core.inc>
	};
	static char answers_buf[NUM_WORDS * sizeof(uint32_t)];
	static struct k_msgq answers;
	const struct device *bio = DEVICE_DT_GET(DT_NODELABEL(bio));
	const struct device *mbox = DEVICE_DT_GET(DT_NODELABEL(bio_mbox));
	int ret;

	k_msgq_init(&answers, answers_buf, sizeof(uint32_t), NUM_WORDS);

	if (!device_is_ready(mbox)) {
		printk("%s is not ready\n", mbox->name);
		return 0;
	}

	ret = mbox_register_callback(mbox, CHANNEL_RX, received, &answers);
	if (ret == 0) {
		ret = mbox_set_enabled(mbox, CHANNEL_RX, true);
	}
	if (ret != 0) {
		printk("Enabling reception failed: %d\n", ret);
		return 0;
	}

	ret = bao1x_bio_load(bio, 0, bio_core_image, sizeof(bio_core_image));
	if (ret == 0) {
		ret = bao1x_bio_start(bio, BIT(0));
	}
	if (ret != 0) {
		printk("Starting BIO core 0 failed: %d\n", ret);
		return 0;
	}

	for (uint32_t word = 40; word < 40 + NUM_WORDS; word++) {
		struct mbox_msg msg = {
			.data = &word,
			.size = sizeof(word),
		};
		uint32_t answer;

		ret = mbox_send(mbox, CHANNEL_TX, &msg);
		if (ret != 0) {
			printk("Sending %u failed: %d\n", word, ret);
			return 0;
		}

		ret = k_msgq_get(&answers, &answer, K_SECONDS(1));
		if (ret != 0) {
			printk("No answer to %u\n", word);
			return 0;
		}

		printk("Sent %u, BIO core 0 answered %u\n", word, answer);
	}

	return 0;
}
