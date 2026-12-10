#ifndef VALIDATION_H
#define VALIDATION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "sampling.h"

struct validation_output {
	bool dht_valid;
	bool pms_valid;
	float temp_calib;
	uint8_t humidity_calib;
	uint16_t pm2_5;
	uint16_t pm10;
};

bool validation_process(const struct sampling_result *in,
			struct validation_output *out_vals,
			char *payload_buf,
			size_t payload_len);

#endif /* VALIDATION_H */