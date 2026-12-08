/* leds.c - driver dos 3 LEDs da placa */
#include "leds.h"
#include "placa_pinos.h"

static const gpio_num_t s_pinos_leds[LEDS_QTD] = { PINO_LED1, PINO_LED2, PINO_LED3 };

esp_err_t leds_configurar(void){
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PINO_LED1) |
                        (1ULL << PINO_LED2) |
                        (1ULL << PINO_LED3),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE
    };
    esp_err_t err = gpio_config(&io_conf);
    leds_apagar_todos();   // garante que os LEDs iniciem apagados
    return err;
}

void leds_definir(int indice, bool ligado){
    if (indice >= 0 && indice < LEDS_QTD) {
        gpio_set_level(s_pinos_leds[indice], ligado ? 1 : 0);
    }
}

void leds_mascara(uint8_t mascara){
    for (int i = 0; i < LEDS_QTD; i++) {
        leds_definir(i, (mascara >> i) & 0x01);
    }
}

void leds_apagar_todos(void){
    leds_mascara(0);
}
