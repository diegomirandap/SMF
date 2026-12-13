#ifndef COMM_THREAD_H
#define COMM_THREAD_H

#include <stddef.h>
#include <stdint.h>

#define COMM_THREAD_CHANNEL  26
#define COMM_THREAD_PAN_ID   0xABCD
#define COMM_THREAD_UDP_PORT 4242

int comm_thread_init(void);
int comm_thread_send(const char *payload, size_t len);

#endif /* COMM_THREAD_H */