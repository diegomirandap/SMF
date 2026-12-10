#ifndef SAMPLING_H
#define SAMPLING_H

#include <stdbool.h>
#include <stdint.h>
#include <zephyr/drivers/sensor.h>
#include "drivers/pms5003.h"

#define SAMPLING_WARMUP 15

struct sampling_result {
	bool dht_ok;
	int dht_err;
	struct sensor_value temp;
	struct sensor_value humidity;

	bool pms_ok;
	int pms_err;
	struct pms5003_data pms;
};

int sampling_init(void);
int sampling_set_pms_sleep(bool sleep);
int sampling_run(struct sampling_result *out);

#endif /* SAMPLING_H */