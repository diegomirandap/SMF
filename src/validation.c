#include "validation.h"

#include <stdio.h>
/*#include <zephyr/sys/printk.h>*/

/* Divisao inteira com arredondamento simetrico para valores com sinal */
static int32_t div_round_i32(int32_t num, int32_t den)
{
	if (num >= 0) {
		return (num + (den / 2)) / den;
	}
	return (num - (den / 2)) / den;
}

/* Divisao inteira com arredondamento para valores sem sinal */
static uint32_t div_round_u32(uint32_t num, uint32_t den)
{
	return (num + (den / 2U)) / den;
}

bool validation_process(const struct sampling_result *in,
			struct validation_output *out_vals,
			char *payload_buf,
			size_t payload_len)
{
	if (!in || !payload_buf || payload_len == 0) {
		return false;
	}

	/* Variaveis para calculo de medias */
	int32_t sum_temp_x10 = 0;
	int32_t sum_hum = 0;
	uint8_t valid_dht_count = 0;

	uint32_t sum_pm25 = 0;
	uint32_t sum_pm10 = 0;
	uint8_t valid_pms_count = 0;

	/* Filtra leituras fora da faixa fisica esperada e acumula apenas amostras validas */
	for (uint8_t i = 0; i < SAMPLING_NUM_SAMPLES; i++) {
		if (in->dht_ok[i]) {
			int16_t t_x10 = in->temp_x10[i];
			uint8_t hum_raw = in->humidity[i];

			/* Faixa nominal do AM2302: -40.0 C (-400) a 80.0 C (800) e 0% a 100% */
			if (t_x10 >= -400 && t_x10 <= 800 && hum_raw <= 100) {
				sum_temp_x10 += (int32_t)t_x10;
				sum_hum += (int32_t)hum_raw;
				valid_dht_count++;
			}
		}

		if (in->pms_ok[i]) {
			uint16_t p25 = in->pms[i].pm2_5_atm;
			uint16_t p10 = in->pms[i].pm10_atm;

			/* Limite superior de descarte para picos irreais */
			if (p25 <= 1000 && p10 <= 2000) {
				sum_pm25 += p25;
				sum_pm10 += p10;
				valid_pms_count++;
			}
		}
	}

	bool dht_ok = (valid_dht_count > 0);
	bool pm_ok = (valid_pms_count > 0);

	int16_t temp_x10 = 0;
	uint8_t hum_cal = 0;
	if (dht_ok) {
		temp_x10 = (int16_t)div_round_i32(sum_temp_x10, (int32_t)valid_dht_count);
		int32_t hum_avg = div_round_i32(sum_hum, (int32_t)valid_dht_count);
		hum_cal = (hum_avg < 0) ? 0U : (uint8_t)hum_avg;
	}

	/* Escala medias de PM2.5 e PM10 para decimos antes de formatar o payload */
	uint16_t pm25_x10 = pm_ok ? (uint16_t)div_round_u32(sum_pm25 * 10U, valid_pms_count) : 0U;
	uint16_t pm10_x10 = pm_ok ? (uint16_t)div_round_u32(sum_pm10 * 10U, valid_pms_count) : 0U;
	/*
	if (!dht_ok) {
		printk("[VALIDATION] Alerta: AM2302 invalido ou fora dos limites fisicos!\n");
	}

	if (!pm_ok) {
		printk("[VALIDATION] Alerta: PMS5003 invalido ou fora da faixa!\n");
	}*/

	if (out_vals) {
		out_vals->dht_valid = dht_ok;
		out_vals->pms_valid = pm_ok;
		out_vals->temp_calib_x10 = temp_x10;
		out_vals->humidity_calib = hum_cal;
		out_vals->pm2_5_x10 = pm25_x10;
		out_vals->pm10_x10 = pm10_x10;
	}

	int t_int = temp_x10 / 10;
	int t_dec = temp_x10 % 10;
	if (t_dec < 0) {
		t_dec = -t_dec;
	}
	const char *t_sign = (temp_x10 < 0 && t_int == 0) ? "-" : "";

	/* Monta o payload CSV conforme disponibilidade dos sensores (completo, parcial ou vazio) */
	if (dht_ok && pm_ok) {
		snprintf(payload_buf, payload_len, "%s%d.%d,%u,%u.%u,%u.%u",
			 t_sign, t_int, t_dec, (unsigned)hum_cal,
			 (unsigned)(pm25_x10 / 10U), (unsigned)(pm25_x10 % 10U),
			 (unsigned)(pm10_x10 / 10U), (unsigned)(pm10_x10 % 10U));
		/*printk("[VALIDATION] Dado Valido -> T: %s%d.%dC | H: %u%% | PM2.5: %u.%u | PM10: %u.%u\n",
		       t_sign, t_int, t_dec, (unsigned)hum_cal,
		       (unsigned)(pm25_x10 / 10U), (unsigned)(pm25_x10 % 10U),
		       (unsigned)(pm10_x10 / 10U), (unsigned)(pm10_x10 % 10U));*/
		return true;
	}

	if (dht_ok) {
		snprintf(payload_buf, payload_len, "%s%d.%d,%u,NA,NA",
			 t_sign, t_int, t_dec, (unsigned)hum_cal);
		/*printk("[VALIDATION] Parcialmente Valido -> T: %s%d.%dC | H: %u%% | PM2.5: NA | PM10: NA\n",
		       t_sign, t_int, t_dec, (unsigned)hum_cal);*/
		return true;
	}

	if (pm_ok) {
		snprintf(payload_buf, payload_len, "NA,NA,%u.%u,%u.%u",
			 (unsigned)(pm25_x10 / 10U), (unsigned)(pm25_x10 % 10U),
			 (unsigned)(pm10_x10 / 10U), (unsigned)(pm10_x10 % 10U));
		/*printk("[VALIDATION] Parcialmente Valido -> T: NA | H: NA | PM2.5: %u.%u | PM10: %u.%u\n",
		       (unsigned)(pm25_x10 / 10U), (unsigned)(pm25_x10 % 10U),
		       (unsigned)(pm10_x10 / 10U), (unsigned)(pm10_x10 % 10U));*/
		return true;
	}

	payload_buf[0] = '\0';
	return false;
}