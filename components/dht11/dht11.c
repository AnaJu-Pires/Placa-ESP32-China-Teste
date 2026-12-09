/*
 * dht11.c - protocolo de 1 fio do DHT11 feito na mao
 * start: ESP puxa p/ 0 por 18ms+ -> sensor responde 80us em 0 e 80us em 1
 * dps vem 40 bits: ~50us em 0 + (26-28us em 1 = bit 0 | ~70us = bit 1)
 * bytes: umid int, umid dec, temp int, temp dec, checksum
 */
#include <stdbool.h>
#include <stdint.h>
#include "dht11.h"
#include "placa_pinos.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "rom/ets_sys.h"

static portMUX_TYPE s_dht_mux = portMUX_INITIALIZER_UNLOCKED;

// espera o pino sair de 'nivel', retorna qto tempo ficou (us) ou -1 se der timeout
static int esperar_nivel_mudar(int nivel, int timeout_us){
    int64_t inicio = esp_timer_get_time();
    while (gpio_get_level(PINO_DHT11) == nivel) {
        if ((esp_timer_get_time() - inicio) > timeout_us) {
            return -1;
        }
    }
    return (int)(esp_timer_get_time() - inicio);
}

esp_err_t dht11_configurar(void){
    gpio_config_t dht_conf = {
        .pin_bit_mask = (1ULL << PINO_DHT11),
        .mode         = GPIO_MODE_INPUT_OUTPUT_OD,   // dreno aberto
        .pull_up_en   = GPIO_PULLUP_ENABLE,          // ajuda o pull-up externo
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE
    };
    esp_err_t err = gpio_config(&dht_conf);
    gpio_set_level(PINO_DHT11, 1);   // repouso em 1
    return err;
}

esp_err_t dht11_ler(int *temperatura_c, int *umidade_pct){
    uint8_t dados[5] = {0};
    bool falhou = false;

    // start: 20ms em 0
    gpio_set_level(PINO_DHT11, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    // daqui p/ frente o tempo é critico, entao sem interrupcao
    portENTER_CRITICAL(&s_dht_mux);
    gpio_set_level(PINO_DHT11, 1);
    ets_delay_us(30);

    // resposta do sensor (80us em 0, 80us em 1)
    if (esperar_nivel_mudar(1, 60) < 0 ||
        esperar_nivel_mudar(0, 100) < 0 ||
        esperar_nivel_mudar(1, 100) < 0) {
        falhou = true;
    }

    for (int i = 0; i < 40 && !falhou; i++) {
        if (esperar_nivel_mudar(0, 80) < 0) {          // ~50us em 0
            falhou = true;
            break;
        }
        int tempo_alto = esperar_nivel_mudar(1, 100);   // 26-28us = 0, ~70us = 1
        if (tempo_alto < 0) {
            falhou = true;
            break;
        }
        dados[i / 8] <<= 1;
        if (tempo_alto > 40) {
            dados[i / 8] |= 1;
        }
    }
    portEXIT_CRITICAL(&s_dht_mux);

    if (falhou) {
        return ESP_ERR_TIMEOUT;
    }
    uint8_t soma = dados[0] + dados[1] + dados[2] + dados[3];
    if (soma != dados[4]) {
        return ESP_ERR_INVALID_CRC;
    }
    *umidade_pct   = dados[0];
    *temperatura_c = dados[2];
    return ESP_OK;
}
