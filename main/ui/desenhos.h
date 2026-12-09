/* desenhos.h - ilustrações da cafeteira para o OLED (xícara, carinhas, ícones) */
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    CARA_FELIZ,
    CARA_SORRISAO,       // boca aberta, olhos fechados de alegria (^ ^)
    CARA_TRISTE,
    CARA_DORMINDO,
    CARA_CONCENTRADA,    // aquecendo: boca reta e gotinha de suor
    CARA_SURPRESA,       // boca em "o"
    CARA_APAIXONADA,     // olhos de coração
    CARA_PISCANDO,
} expressao_t;

// Rosto redondo de raio r centrado em (cx, cy). 'quadro' anima piscadas e detalhes.
void desenho_carinha(int cx, int cy, int r, expressao_t expressao, uint32_t quadro);

// Xícara com pires: canto superior esquerdo em (x, y), ~30x24 px.
// nivel_pct = café dentro (0..100). vapor = desenha fumacinha animada.
void desenho_xicara(int x, int y, int nivel_pct, bool vapor, uint32_t quadro);

// Bico da cafeteira com gotas caindo até y_fim (usado durante a extração)
void desenho_gotejando(int x, int y_bico, int y_fim, uint32_t quadro, int intensidade);

// Termômetro vertical (x, y = topo), altura h, preenchido em pct
void desenho_termometro(int x, int y, int h, int pct);

// Barra de progresso com borda
void desenho_barra(int x, int y, int largura, int altura, int pct);

// Manômetro em arco (meia-lua) com ponteiro: valor de 0 a maximo
void desenho_manometro(int cx, int cy, int r, int valor, int maximo);

// Ícones pequenos 7x8
void icone_gota(int x, int y);
void icone_capsula(int x, int y, bool cheia);
void icone_chama(int x, int y, uint32_t quadro);
void icone_coracao(int x, int y);

// "Zzz" subindo (cafeteira dormindo)
void desenho_zzz(int x, int y, uint32_t quadro);

// Tanque de água com nível
void desenho_tanque(int x, int y, int largura, int altura, int pct, uint32_t quadro);
