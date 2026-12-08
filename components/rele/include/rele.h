/* rele.h - driver do relé K1 (GPIO -> optoacoplador U6 -> transistor Q3 -> bobina 12 V) */
#pragma once

#include <stdbool.h>
#include "esp_err.h"

esp_err_t rele_configurar(void);
void rele_definir(bool ligado);
