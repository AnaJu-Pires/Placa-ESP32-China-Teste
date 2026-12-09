// buzzer.h - buzzer ativo BZ1 (via Q2)
#pragma once

#include <stdbool.h>
#include "esp_err.h"

esp_err_t buzzer_configurar(void);
void buzzer_definir(bool ligado);
