#include "sampling.h"

#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/sys/printk.h>

/* Pino de controle SET do PMS5003 obtido via alias do Devicetree */
#define PMS_SET_NODE DT_ALIAS(pms_set)

static const struct gpio_dt_spec pms_set = GPIO_DT_SPEC_GET(PMS_SET_NODE, gpios);
static const struct device *dht_dev = DEVICE_DT_GET_ONE(aosong_dht);
static bool pms_set_ready;
static bool dht_ready;

/* Converte struct sensor_value (parte inteira + milionesimos) para decimos de grau (ex.: 23.4 C -> 234) */
static int16_t sensor_value_to_x10(const struct sensor_value *val)
{
	int32_t total_x10 = (val->val1 * 10) + (val->val2 / 100000);
	int32_t rem = val->val2 % 100000;

	/* Arredonda para o decimo mais proximo a partir de +/- 0.05 */
	if (rem >= 50000) {
		total_x10++;
	} else if (rem <= -50000) {
		total_x10--;
	}

	return (int16_t)total_x10;
}

/* Converte struct sensor_value para uint8_t arredondado e saturado entre 0 e 255 */
static uint8_t sensor_value_to_u8(const struct sensor_value *val)
{
	int32_t res = val->val1;

	if (val->val2 >= 500000) {
		res++;
	} else if (val->val2 <= -500000) {
		res--;
	}

	if (res < 0) {
		return 0U;
	}
	if (res > 255) {
		return 255U;
	}
	return (uint8_t)res;
}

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

static void print_sample_reading(const struct sampling_result *out, uint8_t idx)
{
	int16_t t_x10 = out->temp_x10[idx];
	int t_int = t_x10 / 10;
	int t_dec = t_x10 % 10;
	const char *t_sign = "";

	if (t_dec < 0) {
		t_dec = -t_dec;
	}
	/* Garante o sinal '-' quando a temperatura está entre -0.9 C e -0.1 C (t_int == 0) */
	if (t_x10 < 0 && t_int == 0) {
		t_sign = "-";
	}

	if (out->dht_ok[idx]) {
		printk("[SAMPLING] #%u DHT: T=%s%d.%dC H=%u%%",
			   idx + 1, t_sign, t_int, t_dec, (unsigned)out->humidity[idx]);
	} else {
		printk("[SAMPLING] #%u DHT: N/A (err %d)",
			   idx + 1, out->dht_err[idx]);
	}

	if (out->pms_ok[idx]) {
		printk(" | PMS: PM2.5=%u PM10=%u\n",
			   (unsigned)out->pms[idx].pm2_5_atm,
			   (unsigned)out->pms[idx].pm10_atm);
	} else {
		printk(" | PMS: N/A (err %d)\n", out->pms_err[idx]);
	}
}

static void read_sample_at(struct sampling_result *out, uint8_t idx)
{
	struct sensor_value raw_temp;
	struct sensor_value raw_hum;

	out->dht_ok[idx] = false;
	out->dht_err[idx] = -ENODEV;
	out->pms_ok[idx] = false;
	out->pms_err[idx] = -ENODEV;

	/* Leitura do PMS5003 via UART */
	out->pms_err[idx] = pms5003_read(&out->pms[idx], 2000);
	if (out->pms_err[idx] == 0) {
		out->pms_ok[idx] = true;
	} else {
		printk("[SAMPLING] Amostra %u: falha ao ler PMS5003 (err %d)\n",
		       idx + 1, out->pms_err[idx]);
	}

	/* Leitura do AM2302 */
	if (!dht_ready || !dht_dev) {
		printk("[SAMPLING] Amostra %u: AM2302 nao inicializado!\n", idx + 1);
		return;
	}

	/* Busca nova amostra no hardware antes de ler os canais */
	out->dht_err[idx] = sensor_sample_fetch(dht_dev);
	if (out->dht_err[idx] != 0) {
		printk("[SAMPLING] Amostra %u: falha ao ler amostra AM2302 (err %d).\n",
		       idx + 1, out->dht_err[idx]);
		return;
	}

	/* Extrai os valores dos canais */
	sensor_channel_get(dht_dev, SENSOR_CHAN_AMBIENT_TEMP, &raw_temp);
	sensor_channel_get(dht_dev, SENSOR_CHAN_HUMIDITY, &raw_hum);

	/* Converte os valores para o formato desejado */
	out->temp_x10[idx] = sensor_value_to_x10(&raw_temp);
	out->humidity[idx] = sensor_value_to_u8(&raw_hum);
	out->dht_ok[idx] = true;

	print_sample_reading(out, idx);
}

int sampling_run(struct sampling_result *out)
{
	uint8_t ok_count = 0;

	if (!out) {
		return -EINVAL;
	}

	memset(out, 0, sizeof(*out));

	/* Acorda o PMS5003 (SET em nivel alto) e aguarda estabilizacao */
	(void)sampling_set_pms_sleep(false);
	printk("[SAMPLING] Aquecendo PMS5003 por %d segundos...\n", SAMPLING_WARMUP);
	k_sleep(K_SECONDS(SAMPLING_WARMUP));

	for (uint8_t i = 0; i < SAMPLING_NUM_SAMPLES; i++) {
		read_sample_at(out, i);

		/* Conta a amostra se ao menos um dos sensores respondeu com sucesso */
		if (out->dht_ok[i] || out->pms_ok[i]) {
			ok_count++;
		}

		/* Aguarda o intervalo entre as amostras */
		if (i + 1 < SAMPLING_NUM_SAMPLES) {
			k_sleep(K_MSEC(SAMPLING_INTERVAL_MS));
		}
	}

	/* Coloca o PMS5003 em modo de repouso */
	(void)sampling_set_pms_sleep(true);

	printk("[SAMPLING] Leitura concluida (%u/%u amostras com dados)\n",
	       ok_count, SAMPLING_NUM_SAMPLES);

	if (ok_count == 0) {
		return (!dht_ready || !dht_dev) ? -ENODEV : out->dht_err[0];
	}

	return 0;
}

bool has_any_pms_ok(const struct sampling_result *res)
{
	for (uint8_t i = 0; i < SAMPLING_NUM_SAMPLES; i++) {
		if (res->pms_ok[i]) {
			return true;
		}
	}
	return false;
}