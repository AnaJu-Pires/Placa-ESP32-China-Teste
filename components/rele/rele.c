// rele K1: nivel alto acende o LED do PC817 -> Q3 satura -> bobina liga
#include "rele.h"
#include "placa_pinos.h"

esp_err_t rele_configurar(void){
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PINO_RELE),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE
    };
    esp_err_t err = gpio_config(&io_conf);
    rele_definir(false);   // comeca desligado
    return err;
}

void rele_definir(bool ligado){
    gpio_set_level(PINO_RELE, ligado ? 1 : 0);
}
