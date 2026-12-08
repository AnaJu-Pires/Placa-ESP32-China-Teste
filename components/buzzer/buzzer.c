/* buzzer.c - buzzer ativo: basta nível alto no GPIO para soar (o próprio buzzer gera o tom) */
#include "buzzer.h"
#include "placa_pinos.h"

esp_err_t buzzer_configurar(void){
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PINO_BUZZER),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE
    };
    esp_err_t err = gpio_config(&io_conf);
    buzzer_definir(false);
    return err;
}

void buzzer_definir(bool ligado){
    gpio_set_level(PINO_BUZZER, ligado ? 1 : 0);
}
