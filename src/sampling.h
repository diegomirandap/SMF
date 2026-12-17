#ifndef SAMPLING_H
#define SAMPLING_H

#include <stdbool.h>
#include <stdint.h>
#include "drivers/pms5003.h"

#define SAMPLING_WARMUP      15
#define SAMPLING_NUM_SAMPLES 3
#define SAMPLING_INTERVAL_MS 1500

struct sampling_result {
	bool dht_ok[SAMPLING_NUM_SAMPLES];
	int dht_err[SAMPLING_NUM_SAMPLES];
	int16_t temp_x10[SAMPLING_NUM_SAMPLES];   /* Ex.: 259 = 25.9 C */
	uint8_t humidity[SAMPLING_NUM_SAMPLES];   /* Ex.: 32  = 32% */

	bool pms_ok[SAMPLING_NUM_SAMPLES];
	int pms_err[SAMPLING_NUM_SAMPLES];
	struct pms5003_data pms[SAMPLING_NUM_SAMPLES];
};

int sampling_init(void);
int sampling_set_pms_sleep(bool sleep);
int sampling_run(struct sampling_result *out);
bool has_any_pms_ok(const struct sampling_result *res);

#endif /* SAMPLING_H */