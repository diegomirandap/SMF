#ifndef HFCLK_H
#define HFCLK_H

#include <stdbool.h>

int hfclk_ctrl_init(void);
int hfclk_ctrl_acquire(void);
void hfclk_ctrl_release_if_needed(void);
bool hfclk_ctrl_is_active(void);

#endif /* HFCLK_H */