/* potenciometro.h - leitura do potenciômetro RV1 pelo ADC1 (GPIO34 -> ADC1_CHANNEL_6) */
#pragma once

#include "esp_err.h"

#define POT_VALOR_MAXIMO  4095   // ADC de 12 bits

esp_err_t potenciometro_configurar(void);

// Lê o valor bruto (0 a 4095) e a tensão em mV.
// Se a calibração do ADC não estiver disponível, a tensão é estimada pela regra de três.
esp_err_t potenciometro_ler(int *valor_bruto, int *tensao_mv);
