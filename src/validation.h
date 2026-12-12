#ifndef VALIDATION_H
#define VALIDATION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "sampling.h"

struct validation_output {
	bool dht_valid;
	bool pms_valid;
	int16_t temp_calib_x10;   /* Ex.: 259 = 25.9 C */
	uint8_t humidity_calib;   /* Ex.: 32  = 32% */
	uint16_t pm2_5_x10;       /* Ex.: 24  = 2.4 ug/m3 */
	uint16_t pm10_x10;        /* Ex.: 31  = 3.1 ug/m3 */
};

bool validation_process(const struct sampling_result *in,
			struct validation_output *out_vals,
			char *payload_buf,
			size_t payload_len);

#endif /* VALIDATION_H */