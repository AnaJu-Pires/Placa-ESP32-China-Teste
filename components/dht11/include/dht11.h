// dht11.h - sensor de temp e umidade (U2)
#pragma once

#include "esp_err.h"

esp_err_t dht11_configurar(void);

// leitura leva ~25ms, n chamar c/ intervalo < 1s
// retorna ESP_OK, ESP_ERR_TIMEOUT ou ESP_ERR_INVALID_CRC
esp_err_t dht11_ler(int *temperatura_c, int *umidade_pct);
