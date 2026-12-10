#include "validation.h"

#include <stdio.h>
#include <zephyr/sys/printk.h>

static float temperature_to_float(const struct sensor_value *val)
{
	return (float)val->val1 + ((float)val->val2 / 1000000.0f);
}

static int8_t humidity_to_int(const struct sensor_value *val)
{
	/* Usa val1 e arredonda val2 (em milionésimos) para o inteiro mais próximo */
	if (val->val2 >= 500000) {
		return val->val1 + 1;
	}
	if (val->val2 <= -500000) {
		return val->val1 - 1;
	}
	return val->val1;
}

bool validation_process(const struct sampling_result *in,
			struct validation_output *out_vals,
			char *payload_buf,
			size_t payload_len)
{
	if (!in || !payload_buf || payload_len == 0) {
		return false;
	}

	float temp_cal = 0.0f;
	int8_t hum_cal = 0;
	uint16_t pm2_5 = 0;
	uint16_t pm10 = 0;
	bool dht_ok = false;
	bool pm_ok = false;

	if (in->dht_ok) {
		float temp_raw = temperature_to_float(&in->temp);
		int8_t hum_raw = humidity_to_int(&in->humidity);

		/* Faixa nominal do AM2302: -40 C a 80 C e 0% a 100% RH */
		dht_ok = (temp_raw >= -40.0f && temp_raw <= 80.0f &&
			hum_raw >= 0 && hum_raw <= 100);

		/* Calibracoes aplicadas aos dados do AM2302 (ajuste conforme necessario) */
		temp_cal = temp_raw - 0.0f;
		hum_cal = hum_raw * 1;
	}

	if (in->pms_ok) {
		pm_ok = (in->pms.pm2_5_atm <= 1000 && in->pms.pm10_atm <= 2000);
		pm2_5 = in->pms.pm2_5_atm;
		pm10 = in->pms.pm10_atm;
	}

	if (!dht_ok) {
		printk("[VALIDATION] Alerta: AM2302 invalido ou fora dos limites fisicos!\n");
	}

	if (!pm_ok) {
		printk("[VALIDATION] Alerta: PMS5003 invalido ou fora da faixa!\n");
	}

	if (out_vals) {
		out_vals->dht_valid = dht_ok;
		out_vals->pms_valid = pm_ok;
		out_vals->temp_calib = temp_cal;
		out_vals->humidity_calib = hum_cal;
		out_vals->pm2_5 = pm_ok ? pm2_5 : 0;
		out_vals->pm10 = pm_ok ? pm10 : 0;
	}

	if (dht_ok && pm_ok) {
		snprintf(payload_buf, payload_len, "%.1f,%d,%u,%u",
			 (double)temp_cal, (int)hum_cal, pm2_5, pm10);
		printk("[VALIDATION] Dado Valido -> T: %.1fC | H: %d%% | PM2.5: %u | PM10: %u\n",
		       (double)temp_cal, (int)hum_cal, pm2_5, pm10);
		return true;
	}

	if (dht_ok) {
		snprintf(payload_buf, payload_len, "%.1f,%d,NA,NA",
			 (double)temp_cal, (int)hum_cal);
		printk("[VALIDATION] Parcialmente Valido -> T: %.1fC | H: %d%% | PM2.5: NA | PM10: NA\n",
		       (double)temp_cal, (int)hum_cal);
		return true;
	}

	if (pm_ok) {
		snprintf(payload_buf, payload_len, "NA,NA,%u,%u", pm2_5, pm10);
		printk("[VALIDATION] Parcialmente Valido -> T: NA | H: NA | PM2.5: %u | PM10: %u\n",
		       pm2_5, pm10);
		return true;
	}

	payload_buf[0] = '\0';
	return false;
}