#include "comm802154.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <nrf_802154.h>
#include <string.h>
#include <errno.h>

#define IEEE802154_FCS_LEN  2U
#define IEEE802154_MAX_PSDU 125U
#define IEEE802154_MHR_LEN  11U

static bool comm_ready;
static bool radio_sleeping;
static uint8_t tx_seq;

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
	nrf_802154_channel_set(COMM_802154_CHANNEL);
	nrf_802154_tx_power_set(COMM_802154_TX_POWER);
	nrf_802154_pan_id_set(pan_le);
	nrf_802154_short_address_set(src_le);
	nrf_802154_promiscuous_set(false);
	nrf_802154_auto_ack_set(false);

	radio_sleeping = nrf_802154_sleep();
	comm_ready = true;

	printk("[802.15.4] INIT OK | PAN=0x%04x SRC=0x%04x CH=%u sleep=%d\n",
	       COMM_802154_PAN_ID, COMM_802154_SRC_SHORT,
	       COMM_802154_CHANNEL, radio_sleeping ? 1 : 0);
	return 0;
}

int comm_802154_send(const char *payload, size_t len)
{
	uint8_t pkt[128];
	size_t mpdu_len;
	nrf_802154_transmit_metadata_t tx_meta = { 0 };
	nrf_802154_tx_error_t tx_err;

	if (!comm_ready || !payload || len == 0U) {
		printk("[802.15.4] SEND ERRO: modulo nao pronto ou payload vazio\n");
		return -EINVAL;
	}

	if (IEEE802154_MHR_LEN + len + IEEE802154_FCS_LEN > IEEE802154_MAX_PSDU) {
		printk("[802.15.4] SEND ERRO: payload muito grande (%u bytes)\n", (unsigned)len);
		return -EMSGSIZE;
	}

	mpdu_len = IEEE802154_MHR_LEN + len;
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

	memcpy(&pkt[1 + IEEE802154_MHR_LEN], payload, len);

	tx_meta.cca = true;

	/* Garante que o radio saia de SLEEP antes de transmitir */
	if (radio_sleeping) {
		radio_sleeping = !nrf_802154_sleep();
	}

	tx_err = nrf_802154_transmit_raw(pkt, &tx_meta);
	if (tx_err != NRF_802154_TX_ERROR_NONE) {
		printk("[802.15.4] SEND ERRO: tx_err=%d\n", (int)tx_err);
		radio_sleeping = nrf_802154_sleep();
		return -EIO;
	}

	/* Pequena pausa para concluir a janela de TX antes de voltar ao repouso */
	k_msleep(10);
	radio_sleeping = nrf_802154_sleep();

	printk("[802.15.4] SEND OK (%uB): %s | sleep=%d\n",
	       (unsigned)len, payload, radio_sleeping ? 1 : 0);
	return 0;
}

void comm_802154_sleep(void)
{
	if (!comm_ready) {
		printk("[802.15.4] SLEEP: nao inicializado\n");
		return;
	}

	radio_sleeping = nrf_802154_sleep();
	printk("[802.15.4] SLEEP: sleep=%d | ready=1\n", radio_sleeping ? 1 : 0);
}