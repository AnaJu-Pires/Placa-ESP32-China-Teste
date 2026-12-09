// uart_ext.h - UART2 no J4 (TX=17, RX=16)
#pragma once

#include <stddef.h>
#include "esp_err.h"

#define UART_EXT_BAUDRATE  115200

esp_err_t uart_ext_configurar(void);
int  uart_ext_enviar(const char *dados, size_t tamanho);
int  uart_ext_receber(char *buffer, size_t tamanho_max, int timeout_ms);  // retorna qtos bytes leu
void uart_ext_limpar_entrada(void);
