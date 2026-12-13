#include "pms5003.h"

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
/*#include <zephyr/sys/printk.h>*/

#define PMS5003_UART_NODE DT_NODELABEL(uart0)
#define PMS5003_FRAME_LEN  32
#define PMS5003_HDR_0      0x42
#define PMS5003_HDR_1      0x4D

static const struct device *uart_dev = DEVICE_DT_GET(PMS5003_UART_NODE);

/* Transformacao de bytes para uint16_t em big-endian */
static uint16_t get_u16_be(const uint8_t *buf, size_t offset)
{
	return ((uint16_t)buf[offset] << 8) | buf[offset + 1];
}

/* Verificacao da integridade do frame */
static bool pms5003_verify_frame(const uint8_t *buf)
{
	uint16_t sum = 0;
	uint16_t expected_cs;

	if (buf[0] != PMS5003_HDR_0 || buf[1] != PMS5003_HDR_1) {
		return false;
	}

	/* Soma dos primeiros 30 bytes (cabecalho + frame length + Data1..Data13) */
	for (size_t i = 0; i < (PMS5003_FRAME_LEN - 2); i++) {
		sum += buf[i];
	}

	expected_cs = get_u16_be(buf, 30);
	return sum == expected_cs;
}

/* Estabelece conexao com o sensor*/
int pms5003_init(void)
{
	if (!device_is_ready(uart_dev)) {
		/*printk("[PMS5003] UART nao esta pronta\n");*/
		return -ENODEV;
	}

	/* Descarta bytes residuais no buffer RX */
	uint8_t c;
	while (uart_poll_in(uart_dev, &c) == 0) {
	}

	return 0;
}

/* Obtem a leitura dos dados */
int pms5003_read(struct pms5003_data *out_data, uint32_t timeout_ms)
{
	uint8_t frame[PMS5003_FRAME_LEN];
	size_t idx = 0;
	int64_t deadline = k_uptime_get() + (int64_t)timeout_ms; /* Tempo limite para evitar loop eterno */

	if (!out_data) {
		return -EINVAL;
	}

	if (!device_is_ready(uart_dev)) {
		return -ENODEV;
	}

	while (k_uptime_get() < deadline) {
		uint8_t byte;

		if (uart_poll_in(uart_dev, &byte) == 0) {
			if (idx == 0 && byte != PMS5003_HDR_0) {
				continue;
			}
			if (idx == 1 && byte != PMS5003_HDR_1) {
				idx = (byte == PMS5003_HDR_0) ? 1 : 0;
				frame[0] = PMS5003_HDR_0;
				continue;
			}

			frame[idx++] = byte;

			if (idx == PMS5003_FRAME_LEN) {
				if (pms5003_verify_frame(frame)) {
					/* out_data->frame_len   = get_u16_be(frame, 2);  */
					/* out_data->pm1_0_cf1   = get_u16_be(frame, 4);  */
					/* out_data->pm2_5_cf1   = get_u16_be(frame, 6);  */
					/* out_data->pm10_cf1    = get_u16_be(frame, 8);  */
					/* out_data->pm1_0_atm   = get_u16_be(frame, 10); */
					out_data->pm2_5_atm = get_u16_be(frame, 12);
                    out_data->pm10_atm  = get_u16_be(frame, 14);
					/* out_data->count_0_3um = get_u16_be(frame, 16); */
					/* out_data->count_0_5um = get_u16_be(frame, 18); */
					/* out_data->count_1_0um = get_u16_be(frame, 20); */
					/* out_data->count_2_5um = get_u16_be(frame, 22); */
					/* out_data->count_5_0um = get_u16_be(frame, 24); */
					/* out_data->count_10um  = get_u16_be(frame, 26); */
					return 0;
				}
				idx = 0;
			}
		} else {
			k_msleep(5);
		}
	}

	return -ETIMEDOUT;
}