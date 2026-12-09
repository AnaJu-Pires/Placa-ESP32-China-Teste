/*
 * oled.h - I2C da placa + OLED SSD1306 (U3) + funcoes de desenho
 * desenha tudo num buffer na RAM (1KB) e só o oled_atualizar() manda pro display,
 * por isso só a task_oled usa essas funcoes
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

// display 0,96" 128x64 (se for o de 128x32 troca p/ 32)
#define OLED_LARGURA        128
#define OLED_ALTURA         64
#define OLED_LINHAS_TEXTO   (OLED_ALTURA / 8)   // 8 linhas de texto
#define OLED_COLUNAS_TEXTO  21                  // 128/6

#define OLED_I2C_FREQ_HZ    400000

// simbolo de grau
#define OLED_GRAU           "\x7F"

esp_err_t i2c_placa_configurar(void);

// scan do barramento, retorna qtos achou
int i2c_placa_escanear(uint8_t *enderecos, int maximo);

// endereco 0x3C ou 0x3D
esp_err_t oled_configurar(uint8_t endereco);

void      oled_limpar(void);
void      oled_escrever(int linha, int coluna, const char *texto);   // texto por linha/coluna
esp_err_t oled_atualizar(void);                                     // manda o buffer p/ o display

// --- desenho (em pixels, cor true = aceso) ---
void oled_pixel(int x, int y, bool cor);
void oled_linha(int x0, int y0, int x1, int y1, bool cor);
void oled_linha_h(int x, int y, int largura, bool cor);
void oled_linha_v(int x, int y, int altura, bool cor);
void oled_retangulo(int x, int y, int largura, int altura, bool cor);
void oled_retangulo_cheio(int x, int y, int largura, int altura, bool cor);
void oled_retangulo_arredondado(int x, int y, int largura, int altura, bool cor);
void oled_circulo(int xc, int yc, int raio, bool cor);
void oled_circulo_cheio(int xc, int yc, int raio, bool cor);

// bitmap 1 bit/pixel, MSB = pixel da esquerda (0 = transparente)
void oled_bitmap(int x, int y, const uint8_t *bitmap, int largura, int altura, bool cor);

// texto c/ escala 1 (6x8), 2 ou 3. retorna o x depois do ultimo char
int  oled_texto(int x, int y, const char *texto, int escala, bool cor);
int  oled_texto_largura(const char *texto, int escala);
void oled_texto_centralizado(int y, const char *texto, int escala, bool cor);
