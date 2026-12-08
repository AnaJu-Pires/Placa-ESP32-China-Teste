/* buzzer.h - driver do buzzer ATIVO (BZ1) acionado pelo transistor Q2 */
#pragma once

#include <stdbool.h>
#include "esp_err.h"

esp_err_t buzzer_configurar(void);
void buzzer_definir(bool ligado);
