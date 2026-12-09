// rele.h - rele K1 (GPIO -> PC817 U6 -> Q3 -> bobina 12V)
#pragma once

#include <stdbool.h>
#include "esp_err.h"

esp_err_t rele_configurar(void);
void rele_definir(bool ligado);
