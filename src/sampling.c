#include "sampling.h"

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/sys/printk.h>

#define PMS_SET_NODE DT_ALIAS(pms_set)

static const struct gpio_dt_spec pms_set = GPIO_DT_SPEC_GET(PMS_SET_NODE, gpios);
static const struct device *dht_dev = DEVICE_DT_GET_ONE(aosong_dht);
static bool pms_set_ready;
static bool dht_ready;

int sampling_set_pms_sleep(bool sleep)
{
	int ret;

	if (!pms_set_ready) {
		return -ENODEV;
	}

	/* GPIO_ACTIVE_HIGH: 1 = ativo/acordado (SET alto), 0 = sleep (SET baixo) */
	ret = gpio_pin_set_dt(&pms_set, sleep ? 0 : 1);
	if (ret < 0) {
		printk("[SAMPLING] Erro ao ajustar pino SET (err %d)\n", ret);
		return ret;
	}

	printk("[SAMPLING] PMS5003 em modo %s\n", sleep ? "SLEEP" : "ATIVO");
	return 0;
}

int sampling_init(void)
{
	int ret = 0;

	if (!gpio_is_ready_dt(&pms_set)) {
		printk("[SAMPLING] AVISO: GPIO SET do PMS5003 nao esta pronto.\n");
		ret = -ENODEV;
	} else {
		/* Inicia em sleep (nivel baixo) para economizar energia ate a primeira amostragem */
		int g_err = gpio_pin_configure_dt(&pms_set, GPIO_OUTPUT_INACTIVE);
		if (g_err < 0) {
			printk("[SAMPLING] AVISO: Falha ao configurar pino SET (err %d)\n", g_err);
			ret = g_err;
		} else {
			pms_set_ready = true;
		}
	}

	if (!dht_dev || !device_is_ready(dht_dev)) {
		dht_ready = false;
		printk("[SAMPLING] AVISO: Dispositivo AM2302 nao esta pronto.\n");
		if (ret == 0) {
			ret = -ENODEV;
		}
	} else {
		dht_ready = true;
	}

	if (pms5003_init() < 0) {
		printk("[SAMPLING] AVISO: PMS5003 UART nao inicializada.\n");
		if (ret == 0) {
			ret = -EIO;
		}
	}

	return ret;
}

int sampling_run(struct sampling_result *out)
{
	if (!out) {
		return -EINVAL;
	}

	out->dht_ok = false;
	out->dht_err = -ENODEV;
	out->pms_ok = false;
	out->pms_err = -ENODEV;

	/* Acorda o PMS5003 (SET em nivel alto) e aguarda estabilizacao */
	(void)sampling_set_pms_sleep(false);
	printk("[SAMPLING] Aquecendo PMS5003 por %d segundos...\n", SAMPLING_WARMUP);
	k_sleep(K_SECONDS(SAMPLING_WARMUP));

	/* Leitura do PMS5003 via UART */
	out->pms_err = pms5003_read(&out->pms, 2000);
	if (out->pms_err == 0) {
		out->pms_ok = true;
	} else {
		printk("[SAMPLING] Falha ao ler PMS5003 (err %d)\n", out->pms_err);
	}

	/* Leitura do AM2302 */
	if (!dht_ready || !dht_dev) {
		printk("[SAMPLING] Erro: Sensor AM2302 nao inicializado!\n");
		return out->pms_ok ? 0 : -ENODEV;
	}

	out->dht_err = sensor_sample_fetch(dht_dev);
	if (out->dht_err != 0) {
		printk("[SAMPLING] Falha ao ler amostra AM2302 (err %d).\n", out->dht_err);
		return out->pms_ok ? 0 : out->dht_err;
	}

	sensor_channel_get(dht_dev, SENSOR_CHAN_AMBIENT_TEMP, &out->temp);
	sensor_channel_get(dht_dev, SENSOR_CHAN_HUMIDITY, &out->humidity);
	out->dht_ok = true;

	printk("[SAMPLING] Leitura concluida\n");
	return 0;
}