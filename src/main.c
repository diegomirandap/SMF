#include <zephyr/kernel.h>
/*#include <zephyr/drivers/gpio.h>*/
#include <zephyr/smf.h>
/*#include <zephyr/sys/printk.h>*/
#include <stdbool.h>
#include <string.h>
#include "drivers/hfclk.h"
#include "drivers/comm_thread.h"
#include "sampling.h"
#include "validation.h"

/* Definicao do LED no Devicetree */
/*#define LED0_NODE DT_ALIAS(led0)
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED0_NODE, gpios);*/

/* Definicao dos Estados da FSM */
enum sensor_fsm_states {
	STATE_SAMPLING,
	STATE_VALIDATION,
	STATE_TX,
	STATE_DEEPSLEEP,
	MAX_STATES
};

/* Instancia do Contexto da FSM */
static struct smf_ctx s_ctx;

/* Variaveis de Dados */
static struct sampling_result last_sample;
static struct validation_output last_valid_vals;
static char payload_buffer[64];
static bool has_payload;

/* Variavel global configuravel para o tempo de sleep (em segundos) */
static uint32_t sleep_interval_sec = 127;

/* Declaracao antecipada das funcoes de estado */
static enum smf_state_result state_sampling_run(void *obj);
static enum smf_state_result state_validation_run(void *obj);
static enum smf_state_result state_tx_run(void *obj);
static enum smf_state_result state_deepsleep_run(void *obj);

/* Mapeamento dos estados na tabela do Zephyr SMF */
static const struct smf_state states[MAX_STATES] = {
	[STATE_SAMPLING]   = SMF_CREATE_STATE(NULL, state_sampling_run, NULL, NULL, NULL),
	[STATE_VALIDATION] = SMF_CREATE_STATE(NULL, state_validation_run, NULL, NULL, NULL),
	[STATE_TX]         = SMF_CREATE_STATE(NULL, state_tx_run, NULL, NULL, NULL),
	[STATE_DEEPSLEEP]  = SMF_CREATE_STATE(NULL, state_deepsleep_run, NULL, NULL, NULL),
};

static bool has_any_pms_ok(const struct sampling_result *res)
{
	for (uint8_t i = 0; i < SAMPLING_NUM_SAMPLES; i++) {
		if (res->pms_ok[i]) {
			return true;
		}
	}
	return false;
}

/* 1. Estado de Leitura */
static enum smf_state_result state_sampling_run(void *obj)
{
	int err;

	ARG_UNUSED(obj);

	if (hfclk_ctrl_acquire() < 0) {
		smf_set_state(&s_ctx, &states[STATE_DEEPSLEEP]);
		return 0;
	}

	/*gpio_pin_set_dt(&led, 1);*/

	err = sampling_run(&last_sample);
	/*gpio_pin_set_dt(&led, 0);*/

	if (err != 0 && !has_any_pms_ok(&last_sample)) {
		hfclk_ctrl_release_if_needed();
		smf_set_state(&s_ctx, &states[STATE_DEEPSLEEP]);
		return 0;
	}

	smf_set_state(&s_ctx, &states[STATE_VALIDATION]);
	return 0;
}

/* 2. Estado de Validacao de Integridade e Formatacao */
static enum smf_state_result state_validation_run(void *obj)
{
	bool ok;

	ARG_UNUSED(obj);

	/*gpio_pin_set_dt(&led, 1);
	k_sleep(K_MSEC(100));
	gpio_pin_set_dt(&led, 0);*/

	payload_buffer[0] = '\0';
	ok = validation_process(&last_sample, &last_valid_vals,
				payload_buffer, sizeof(payload_buffer));
	has_payload = (ok && payload_buffer[0] != '\0');

	if (has_payload) {
		smf_set_state(&s_ctx, &states[STATE_TX]);
	} else {
		hfclk_ctrl_release_if_needed();
		smf_set_state(&s_ctx, &states[STATE_DEEPSLEEP]);
	}
	return 0;
}

/* 3. Estado de Envio de Dados */
static enum smf_state_result state_tx_run(void *obj)
{
	size_t len;

	ARG_UNUSED(obj);

	len = strnlen(payload_buffer, sizeof(payload_buffer));
	if (has_payload && len > 0) {
		(void)hfclk_ctrl_acquire();
		/*gpio_pin_set_dt(&led, 1);*/
		(void)comm_thread_send(payload_buffer, len);
		/*gpio_pin_set_dt(&led, 0);*/
	}

	has_payload = false;
	hfclk_ctrl_release_if_needed();
	smf_set_state(&s_ctx, &states[STATE_DEEPSLEEP]);
	return 0;
}
/* 4. Estado de DeepSleep / Repouso com Tempo Configuravel */
static enum smf_state_result state_deepsleep_run(void *obj)
{
	ARG_UNUSED(obj);

	/*gpio_pin_set_dt(&led, 0);*/
	(void)sampling_set_pms_sleep(true);
	hfclk_ctrl_release_if_needed();

	/*printk("[DEEPSLEEP] Entrando em repouso por %u segundos...\n", sleep_interval_sec);*/
	k_sleep(K_SECONDS(sleep_interval_sec));

	smf_set_state(&s_ctx, &states[STATE_SAMPLING]);
	return 0;
}

int main(void)
{
	int ret;

	(void)hfclk_ctrl_init();

	/*if (!gpio_is_ready_dt(&led)) {
		return 0;
	}

	ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
	if (ret < 0) {
		return 0;
	}*/

	/* Inicializa modulos */
	(void)comm_thread_init();
	(void)sampling_init();

	smf_set_initial(&s_ctx, &states[STATE_DEEPSLEEP]);

	while (1) {
		ret = smf_run_state(&s_ctx);
		if (ret) {
			break;
		}
	}

	return 0;
}