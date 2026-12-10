#ifndef PMS5003_H
#define PMS5003_H

#include <stdint.h>
#include <stdbool.h>

struct pms5003_data {
    /* uint16_t frame_len; */
    /* Concentracao (ug/m3) - CF=1 standard particle */
	/* uint16_t pm1_0_cf1; */   /* Data1: PM1.0 (CF=1, standard particle) */
	/* uint16_t pm2_5_cf1; */   /* Data2: PM2.5 (CF=1, standard particle) */
	/* uint16_t pm10_cf1; */    /* Data3: PM10 (CF=1, standard particle) */
    /* Concentracao (ug/m3) - under atmospheric environment */
	/* uint16_t pm1_0_atm; */   /* Data4: PM1.0 (under atmospheric environment) */
	uint16_t pm2_5_atm; /* Data5: PM2.5 (under atmospheric environment) */
    uint16_t pm10_atm;  /* Data6: PM10 (under atmospheric environment) */
    /* Numero de particulas em 0.1 L de ar */
	/* uint16_t count_0_3um; */ /* Data7: > 0.3 um em 0.1 L */
	/* uint16_t count_0_5um; */ /* Data8: > 0.5 um em 0.1 L */
	/* uint16_t count_1_0um; */ /* Data9: > 1.0 um em 0.1 L */
	/* uint16_t count_2_5um; */ /* Data10: > 2.5 um em 0.1 L */
	/* uint16_t count_5_0um; */ /* Data11: > 5.0 um em 0.1 L */
	/* uint16_t count_10um; */  /* Data12: > 10 um em 0.1 L */
};

int pms5003_init(void);
int pms5003_read(struct pms5003_data *out_data, uint32_t timeout_ms);

#endif /* PMS5003_H */