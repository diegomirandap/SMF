#include "comm_thread.h"

#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
/*#include <zephyr/sys/printk.h>*/
#include <zephyr/net/openthread.h>
#include <openthread/instance.h>
#include <openthread/ip6.h>
#include <openthread/thread.h>
#include <openthread/link.h>
#include <openthread/dataset.h>
#include <openthread/message.h>
#include <openthread/udp.h>

/* Multicast link-local all nodes (ff02::1) */
#define THREAD_DST_IPV6 "ff02::1"

static otUdpSocket ot_udp_sock;
static otIp6Address dst_ip6;
static bool udp_open;
static bool thread_ready;

/* Configuracao da redde Thread */
static void configure_thread_network(void)
{
	otInstance *ot = openthread_get_default_instance();
	otOperationalDataset dataset;
	otError ot_err;

	if (!ot) {
		/*printk("[THREAD] Aviso: instancia OpenThread nula\n");*/
		return;
	}

	/* Configura o conjunto de parametros operacionaisda rede  */
	memset(&dataset, 0, sizeof(dataset));

	dataset.mActiveTimestamp.mSeconds = 1;
	dataset.mComponents.mIsActiveTimestampPresent = true;

	dataset.mChannel = COMM_THREAD_CHANNEL;
	dataset.mComponents.mIsChannelPresent = true;

	dataset.mPanId = COMM_THREAD_PAN_ID;
	dataset.mComponents.mIsPanIdPresent = true;

	dataset.mMeshLocalPrefix.m8[0] = 0xfd;
	dataset.mMeshLocalPrefix.m8[1] = 0xde;
	dataset.mMeshLocalPrefix.m8[2] = 0xad;
	dataset.mMeshLocalPrefix.m8[3] = 0x00;
	dataset.mMeshLocalPrefix.m8[4] = 0xbe;
	dataset.mMeshLocalPrefix.m8[5] = 0xef;
	dataset.mMeshLocalPrefix.m8[6] = 0x00;
	dataset.mMeshLocalPrefix.m8[7] = 0x00;
	dataset.mComponents.mIsMeshLocalPrefixPresent = true;

	static const uint8_t net_key[16] = {
		0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
		0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff
	};
	memcpy(dataset.mNetworkKey.m8, net_key, sizeof(net_key));
	dataset.mComponents.mIsNetworkKeyPresent = true;

	static const char net_name[] = "SMF-Thread";
	size_t name_len = strlen(net_name);
	if (name_len > OT_NETWORK_NAME_MAX_SIZE) {
		name_len = OT_NETWORK_NAME_MAX_SIZE;
	}
	memcpy(dataset.mNetworkName.m8, net_name, name_len);
	dataset.mComponents.mIsNetworkNamePresent = true;

	/* Aplica o conjunto de parametros operacionais */
	openthread_mutex_lock();
	/*
	ot_err = otDatasetSetActive(ot, &dataset);
	if (ot_err != OT_ERROR_NONE) {
		printk("[THREAD] Falha otDatasetSetActive (err %d)\n", (int)ot_err);
	}
	ot_err = otIp6SetEnabled(ot, true);
	if (ot_err != OT_ERROR_NONE) {
		printk("[THREAD] Falha otIp6SetEnabled (err %d)\n", (int)ot_err);
	}
	ot_err = otThreadSetEnabled(ot, true);
	if (ot_err != OT_ERROR_NONE) {
		printk("[THREAD] Falha otThreadSetEnabled (err %d)\n", (int)ot_err);
	}*/
	openthread_mutex_unlock();
}

/* Callback para recepcao de mensagens UDP */
static void udp_rx_cb(void *aContext, otMessage *aMessage, const otMessageInfo *aMessageInfo)
{
	ARG_UNUSED(aContext);
	ARG_UNUSED(aMessage);
	ARG_UNUSED(aMessageInfo);
}

/* Incializacao do modulo */
int comm_thread_init(void)
{
	otInstance *ot;
	otError ot_err;

	configure_thread_network();

	/* Configura o endereco IP de destino */
	memset(&dst_ip6, 0, sizeof(dst_ip6));
	ot_err = otIp6AddressFromString(THREAD_DST_IPV6, &dst_ip6);
	if (ot_err != OT_ERROR_NONE) {
		/*printk("[THREAD] Endereco IPv6 invalido (err %d)\n", (int)ot_err);*/
		return -EINVAL;
	}

	/* Abre o socket UDP */
	ot = openthread_get_default_instance();
	if (ot) {
		memset(&ot_udp_sock, 0, sizeof(ot_udp_sock));
		openthread_mutex_lock();
		ot_err = otUdpOpen(ot, &ot_udp_sock, udp_rx_cb, NULL);
		openthread_mutex_unlock();
		if (ot_err == OT_ERROR_NONE) {
			udp_open = true;
		} /*else {
			printk("[THREAD] Aviso otUdpOpen (err %d)\n", (int)ot_err);
		}*/
	}

	thread_ready = true;
	/*printk("[THREAD] Thread inicializado (canal %d, PAN 0x%04x, porta %d)\n",
	       COMM_THREAD_CHANNEL, COMM_THREAD_PAN_ID, COMM_THREAD_UDP_PORT);*/
	return 0;
}

/* Envia uma mensagem UDP na rede*/
int comm_thread_send(const char *payload, size_t len)
{
	otInstance *ot;
	otDeviceRole role = OT_DEVICE_ROLE_DISABLED;
	otMessage *msg = NULL;
	otMessageInfo msg_info;
	otError ot_err;

	if (!thread_ready || !payload || len == 0) {
		return -EINVAL;
	}

	ot = openthread_get_default_instance();
	if (!ot) {
		/*printk("[THREAD] Falha no envio: instancia OpenThread nula\n");*/
		return -ENODEV;
	}

	/* Obtem o papel do dispositivo na rede Thread */
	openthread_mutex_lock();
	role = otThreadGetDeviceRole(ot);
	openthread_mutex_unlock();

	/* Configura as informacoes da mensagem */
	memset(&msg_info, 0, sizeof(msg_info));
	msg_info.mPeerAddr = dst_ip6;
	msg_info.mPeerPort = COMM_THREAD_UDP_PORT;

	/* Configura o socket UDP se nao estiver aberto */
	openthread_mutex_lock();
	if (!udp_open) {
		ot_err = otUdpOpen(ot, &ot_udp_sock, udp_rx_cb, NULL);
		if (ot_err != OT_ERROR_NONE) {
			openthread_mutex_unlock();
			/*printk("[THREAD] Falha ao abrir socket OT UDP (err %d)\n", (int)ot_err);*/
			return -EIO;
		}
		udp_open = true;
	}
	/* Aloca uma nova mensagem UDP */
	msg = otUdpNewMessage(ot, NULL);
	if (!msg) {
		openthread_mutex_unlock();
		/*printk("[THREAD] Falha ao alocar otMessage\n");*/
		return -ENOMEM;
	}
	/* Anexa o payload na mensagem */
	ot_err = otMessageAppend(msg, payload, (uint16_t)len);
	if (ot_err != OT_ERROR_NONE) {
		otMessageFree(msg);
		openthread_mutex_unlock();
		/*printk("[THREAD] Falha ao anexar payload (err %d)\n", (int)ot_err);*/
		return -EIO;
	}
	/* Envia a mensagem UDP */
	ot_err = otUdpSend(ot, &ot_udp_sock, msg, &msg_info);
	openthread_mutex_unlock();

	if (ot_err != OT_ERROR_NONE) {
		otMessageFree(msg);
		/*printk("[THREAD] Falha otUdpSend (err %d)\n", (int)ot_err);*/
		return -EIO;
	}

	/*printk("[THREAD] Payload enviado (%u bytes, role=%d): %.*s\n",
	       (unsigned)len, (int)role, (int)len, payload);*/
	return 0;
}