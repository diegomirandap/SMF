#ifndef COMM_802154_H_
#define COMM_802154_H_

#include <stddef.h>
#include <stdint.h>

#define COMM_802154_CHANNEL     26U
#define COMM_802154_TX_POWER    0
#define COMM_802154_PAN_ID      0xABCDU /* ID do PAN */
#define COMM_802154_DST_SHORT   0xFFFFU /* Destino em broadcast */
#define COMM_802154_SRC_SHORT   0x0002U /* Origem */

int comm_802154_init(void);
int comm_802154_send(const char *payload, size_t len);
void comm_802154_sleep(void);

#endif /* COMM_802154_H_ */