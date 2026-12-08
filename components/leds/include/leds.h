/* leds.h - driver dos 3 LEDs da placa (D2, D3, D4) */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#define LEDS_QTD 3

esp_err_t leds_configurar(void);
void leds_definir(int indice, bool ligado);   // indice 0, 1 ou 2
void leds_mascara(uint8_t mascara);            // bit0 = LED1, bit1 = LED2, bit2 = LED3
void leds_apagar_todos(void);
