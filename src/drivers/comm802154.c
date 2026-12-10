#include "comm802154.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <nrf_802154.h>
#include <string.h>
#include <errno.h>

#define IEEE802154_CHANNEL   26U
#define IEEE802154_TX_POWER  0
#define IEEE802154_FCS_LEN   2U
#define IEEE802154_MAX_PSDU  125U

static bool comm_ready;
static bool radio_asleep;
static uint8_t tx_seq;
static volatile bool tx_done;
static volatile bool tx_failed;
static volatile nrf_802154_tx_error_t last_tx_err;

void nrf_802154_tx_started(const uint8_t *p_frame)
{
	ARG_UNUSED(p_frame);
}

void nrf_802154_transmitted_raw(uint8_t *p_frame,
				const nrf_802154_transmit_done_metadata_t *p_metadata)
{
	ARG_UNUSED(p_frame);
	ARG_UNUSED(p_metadata);
	tx_failed = false;
	tx_done = true;
}

void nrf_802154_tx_failed(uint8_t *p_frame,
			  nrf_802154_tx_error_t error,
			  const nrf_802154_transmit_done_metadata_t *p_metadata)
{
	ARG_UNUSED(p_frame);
	ARG_UNUSED(p_metadata);
	last_tx_err = error;
	tx_failed = true;
	tx_done = true;
}

int comm_802154_init(void)
{
	uint8_t pan_le[2] = {
		(uint8_t)(COMM_802154_PAN_ID & 0xFFU),
		(uint8_t)((COMM_802154_PAN_ID >> 8) & 0xFFU),
	};
	uint8_t src_le[2] = {
		(uint8_t)(COMM_802154_SRC_SHORT & 0xFFU),
		(uint8_t)((COMM_802154_SRC_SHORT >> 8) & 0xFFU),
	};

	nrf_802154_init();
	nrf_802154_channel_set(IEEE802154_CHANNEL);
	nrf_802154_tx_power_set(IEEE802154_TX_POWER);
	nrf_802154_pan_id_set(pan_le);
	nrf_802154_short_address_set(src_le);
	nrf_802154_promiscuous_set(false);
	nrf_802154_auto_ack_set(false);

	radio_asleep = nrf_802154_sleep();
	comm_ready = true;

	printk("[802.15.4] Status INIT: OK nrf_802154 (PAN 0x%04x, SRC 0x%04x, CH %u, sleep=%d)\n",
	       COMM_802154_PAN_ID, COMM_802154_SRC_SHORT,
	       IEEE802154_CHANNEL, radio_asleep ? 1 : 0);
	return 0;
}

int comm_802154_send(const char *payload, size_t len)
{
	/* Buffer raw do driver nrf_802154:
	 * pkt[0] = tamanho total (MHR + payload + FCS)
	 * pkt[1..2] = FCF, pkt[3] = Seq, pkt[4..5] = Dst PAN, pkt[6..7] = Dst Short,
	 * pkt[8..9] = Src PAN, pkt[10..11] = Src Short, pkt[12..] = payload
	 */
	uint8_t pkt[128];
	const size_t mhr_len = 11U;
	size_t mpdu_len;
	nrf_802154_transmit_metadata_t tx_meta = { 0 };

	tx_meta.cca = true;
	int64_t deadline;

	if (!comm_ready || !payload || len == 0U) {
		printk("[802.15.4] Status SEND: modulo nao pronto ou payload invalido\n");
		return -EINVAL;
	}

	if (mhr_len + len + IEEE802154_FCS_LEN > IEEE802154_MAX_PSDU) {
		printk("[802.15.4] Status SEND: payload excede tamanho maximo 802.15.4\n");
		return -EMSGSIZE;
	}

	mpdu_len = mhr_len + len;
	pkt[0] = (uint8_t)(mpdu_len + IEEE802154_FCS_LEN);

	/* Frame Control: Data frame (0x0001), short dest & short src addr */
	pkt[1] = 0x01U;
	pkt[2] = 0x88U;
	pkt[3] = tx_seq++;

	/* Destination PAN ID (little-endian) */
	pkt[4] = (uint8_t)(COMM_802154_PAN_ID & 0xFFU);
	pkt[5] = (uint8_t)((COMM_802154_PAN_ID >> 8) & 0xFFU);

	/* Destination Short Address (0xFFFF broadcast) */
	pkt[6] = (uint8_t)(COMM_802154_DST_SHORT & 0xFFU);
	pkt[7] = (uint8_t)((COMM_802154_DST_SHORT >> 8) & 0xFFU);

	/* Source PAN ID */
	pkt[8] = (uint8_t)(COMM_802154_PAN_ID & 0xFFU);
	pkt[9] = (uint8_t)((COMM_802154_PAN_ID >> 8) & 0xFFU);

	/* Source Short Address */
	pkt[10] = (uint8_t)(COMM_802154_SRC_SHORT & 0xFFU);
	pkt[11] = (uint8_t)((COMM_802154_SRC_SHORT >> 8) & 0xFFU);

	memcpy(&pkt[1 + mhr_len], payload, len);

	if (radio_asleep) {
		radio_asleep = !nrf_802154_sleep();
	}

	tx_done = false;
	tx_failed = false;

	if (!nrf_802154_transmit_raw(pkt, &tx_meta)) {
		printk("[802.15.4] Status SEND: falha ao disparar transmit_raw\n");
		radio_asleep = nrf_802154_sleep();
		return -EIO;
	}

	deadline = k_uptime_get() + 200;
	while (!tx_done && k_uptime_get() < deadline) {
		k_msleep(1);
	}

	if (!tx_done) {
		printk("[802.15.4] Status SEND: timeout aguardando TX\n");
		radio_asleep = nrf_802154_sleep();
		return -ETIMEDOUT;
	}

	if (tx_failed) {
		printk("[802.15.4] Status SEND: erro TX driver (%d)\n", (int)last_tx_err);
		radio_asleep = nrf_802154_sleep();
		return -EIO;
	}

	printk("[802.15.4] Status SEND: OK (%u bytes payload): %s\n", (unsigned)len, payload);
	return 0;
}

void comm_802154_sleep(void)
{
	bool ok = nrf_802154_sleep();

	if (ok) {
		radio_asleep = true;
	}

	printk("[802.15.4] Status SLEEP: nrf_802154_sleep=%s | asleep=%d | ready=%d\n",
	       ok ? "OK" : "BUSY/ERR",
	       radio_asleep ? 1 : 0,
	       comm_ready ? 1 : 0);
}