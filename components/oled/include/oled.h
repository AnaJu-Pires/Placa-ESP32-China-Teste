/*
 * oled.h - barramento I2C da placa + display OLED SSD1306 (U3)
 *
 * O mesmo barramento atende os conectores J2 e J3, por isso a varredura (scan)
 * também fica neste módulo.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

// Display comprado: 0,96" 128x64. Se usar o de 0,91" (128x32), troque para 32.
#define OLED_LARGURA        128
#define OLED_ALTURA         64
#define OLED_LINHAS_TEXTO   (OLED_ALTURA / 8)   // 8 linhas de texto (fonte 5x7 + espaço)
#define OLED_COLUNAS_TEXTO  21                  // 128 / 6 pixels por caractere

#define OLED_I2C_FREQ_HZ    400000

esp_err_t i2c_placa_configurar(void);

// Procura dispositivos no barramento. Preenche 'enderecos' e retorna quantos achou.
int i2c_placa_escanear(uint8_t *enderecos, int maximo);

// Inicializa o SSD1306 no endereço indicado (0x3C ou 0x3D).
esp_err_t oled_configurar(uint8_t endereco);

void      oled_limpar(void);
void      oled_escrever(int linha, int coluna, const char *texto);   // só no buffer
esp_err_t oled_atualizar(void);                                     // envia o buffer ao display
