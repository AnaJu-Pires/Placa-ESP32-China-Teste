// desenhos.h - desenhos do OLED (xicara, carinhas, icones)
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    CARA_FELIZ,
    CARA_SORRISAO,       // ^ ^
    CARA_TRISTE,
    CARA_DORMINDO,
    CARA_CONCENTRADA,    // aquecendo (gota de suor)
    CARA_SURPRESA,       // boca em "o"
    CARA_APAIXONADA,     // olhos de coração
    CARA_PISCANDO,
} expressao_t;

// carinha de raio r no centro (cx, cy)
void desenho_carinha(int cx, int cy, int r, expressao_t expressao, uint32_t quadro);

// xicara ~30x24 a partir de (x, y), nivel 0-100, vapor = fumacinha
void desenho_xicara(int x, int y, int nivel_pct, bool vapor, uint32_t quadro);

// bico c/ gotas caindo ate y_fim (extracao)
void desenho_gotejando(int x, int y_bico, int y_fim, uint32_t quadro, int intensidade);

// termometro de altura h
void desenho_termometro(int x, int y, int h, int pct);

// barra de progresso
void desenho_barra(int x, int y, int largura, int altura, int pct);

// icones pequenos
void icone_gota(int x, int y);
void icone_capsula(int x, int y, bool cheia);
void icone_chama(int x, int y, uint32_t quadro);
void icone_coracao(int x, int y);

// zzz (dormindo)
void desenho_zzz(int x, int y, uint32_t quadro);

// tanque de agua
void desenho_tanque(int x, int y, int largura, int altura, int pct, uint32_t quadro);
