/* botoes.c - driver das entradas digitais da placa */
#include "botoes.h"
#include "placa_pinos.h"

esp_err_t botoes_configurar(void){
    // A placa já tem pull-up externo de 10k em cada entrada.
    // O pull-up interno também é ligado: não atrapalha e cobre um resistor esquecido na montagem.
    gpio_config_t btn_conf = {
        .pin_bit_mask = (1ULL << PINO_BOTAO1) |
                        (1ULL << PINO_BOTAO2) |
                        (1ULL << PINO_CHAVE),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE
    };
    return gpio_config(&btn_conf);
}

bool botao1_pressionado(void){ return gpio_get_level(PINO_BOTAO1) == 0; }
bool botao2_pressionado(void){ return gpio_get_level(PINO_BOTAO2) == 0; }
bool chave_ligada(void)      { return gpio_get_level(PINO_CHAVE)  == 0; }
