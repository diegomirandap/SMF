#include "hfclk.h"

#include <zephyr/kernel.h>
#include <zephyr/drivers/clock_control/nrf_clock_control.h>
#include <zephyr/sys/onoff.h>
/*#include <zephyr/sys/printk.h>*/

static struct onoff_manager *hfclk_mgr;
static struct onoff_client hfclk_cli;
static bool hfclk_active;

/* Inicializa o controle do HFCLK */
int hfclk_ctrl_init(void)
{
	hfclk_mgr = z_nrf_clock_control_get_onoff(CLOCK_CONTROL_NRF_SUBSYS_HF);
	if (!hfclk_mgr) {
		/*printk("[HFCLK] AVISO: Gerenciador HFCLK nao disponivel.\n");*/
		return -ENODEV;
	}

	/*printk("[HFCLK] Gerenciador inicializado (estado: inativo)\n");*/
	return 0;
}

/* Controle  do HFCLK */
int hfclk_ctrl_acquire(void)
{
	int err;

	if (!hfclk_mgr) {
		return 0;
	}

	if (hfclk_active) {
		/*printk("[HFCLK] Ja ativo, reutilizando...\n");*/
		return 0;
	}

	/*printk("[HFCLK] Solicitando ativacao...\n");*/

	sys_notify_init_spinwait(&hfclk_cli.notify);
	err = onoff_request(hfclk_mgr, &hfclk_cli);
	if (err < 0) {
		/*printk("[HFCLK] Falha ao solicitar HFCLK (err %d)\n", err);*/
		return err;
	}

	while (sys_notify_fetch_result(&hfclk_cli.notify, &err) == -EAGAIN) {
		/* Aguarda conclusao da ativacao do HFCLK */
	}

	if (err < 0) {
		/*printk("[HFCLK] Erro na ativacao do HFCLK (err %d)\n", err);*/
		return err;
	}

	hfclk_active = true;
	/*printk("[HFCLK] ATIVADO com sucesso\n");*/
	return 0;
}

/* Libera o HFCLK se estiver ativo */
void hfclk_ctrl_release_if_needed(void)
{
	int err;

	if (!hfclk_mgr) {
		return;
	}

	if (!hfclk_active) {
		/*printk("[HFCLK] Ja inativo, nada a liberar\n");*/
		return;
	}

	/*printk("[HFCLK] Liberando / desativando...\n");*/

	err = onoff_release(hfclk_mgr);
	if (err < 0) {
		/*printk("[HFCLK] Falha ao liberar HFCLK (err %d)\n", err);*/
		return;
	}

	hfclk_active = false;
	/*printk("[HFCLK] DESATIVADO / liberado com sucesso\n");*/
}

bool hfclk_ctrl_is_active(void)
{
	return hfclk_active;
}