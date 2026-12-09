// potenciometro.h - pot RV1 no ADC1 (GPIO34)
#pragma once

#include "esp_err.h"

#define POT_VALOR_MAXIMO  4095   // ADC 12 bits

esp_err_t potenciometro_configurar(void);

// le o valor bruto (0-4095) e a tensao em mV (sem calibracao estima por regra de 3)
esp_err_t potenciometro_ler(int *valor_bruto, int *tensao_mv);
