// botoes.h - BT1 (SW1), BT2 (SW2) e chave DIP (SW3)
#pragma once

#include <stdbool.h>
#include "esp_err.h"

esp_err_t botoes_configurar(void);
bool botao1_pressionado(void);   // apertado = nivel 0
bool botao2_pressionado(void);   // apertado = nivel 0
bool chave_ligada(void);         // ON = fechada p/ GND
