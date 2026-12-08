/* botoes.h - driver das entradas digitais: SW1 (BT1), SW2 (BT2) e chave DIP SW3 */
#pragma once

#include <stdbool.h>
#include "esp_err.h"

esp_err_t botoes_configurar(void);
bool botao1_pressionado(void);   // true quando SW1 está apertado (nível 0)
bool botao2_pressionado(void);   // true quando SW2 está apertado (nível 0)
bool chave_ligada(void);         // true quando a chave DIP SW3 está em ON (fechada para GND)
