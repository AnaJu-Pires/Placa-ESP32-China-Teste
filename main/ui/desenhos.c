/*
 * desenhos.c - ilustrações feitas só com as primitivas do driver do OLED
 * (pixel, linha, círculo, retângulo e bitmaps pequenos). 'quadro' é o contador de
 * quadros da task_oled (~10 por segundo) e serve para animar.
 */
#include <math.h>
#include "desenhos.h"
#include "oled.h"

#define PI_F 3.14159265f

// Deslocamento horizontal da fumaça (uma "onda" de 8 passos)
static const int8_t onda[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };

// ---------------- bitmaps (1 = pixel aceso, bit mais significativo à esquerda) ----------------
static const uint8_t bmp_gota[]          = { 0x20, 0x20, 0x70, 0x70, 0xF8, 0xF8, 0x70 };      // 5x7
static const uint8_t bmp_capsula_cheia[] = { 0xFE, 0xFE, 0x7C, 0x7C, 0x38, 0x38 };            // 7x6
static const uint8_t bmp_capsula_vazia[] = { 0xFE, 0x82, 0x44, 0x44, 0x28, 0x38 };            // 7x6
static const uint8_t bmp_chama[2][7]     = { { 0x20, 0x68, 0x78, 0xF8, 0xD8, 0x88, 0x70 },
                                             { 0x10, 0xB0, 0xF0, 0xF8, 0xD8, 0x88, 0x70 } };  // 5x7 (ponta vazada)
static const uint8_t bmp_coracao[]       = { 0x6C, 0xFE, 0xFE, 0x7C, 0x38, 0x10 };            // 7x6
static const uint8_t bmp_coracao_mini[]  = { 0x50, 0xF8, 0xF8, 0x70, 0x20 };                  // 5x5

void icone_gota(int x, int y)                  { oled_bitmap(x, y, bmp_gota, 5, 7, true); }
void icone_capsula(int x, int y, bool cheia)   { oled_bitmap(x, y, cheia ? bmp_capsula_cheia : bmp_capsula_vazia, 7, 6, true); }
void icone_chama(int x, int y, uint32_t quadro){ oled_bitmap(x, y, bmp_chama[(quadro / 2) % 2], 5, 7, true); }
void icone_coracao(int x, int y)               { oled_bitmap(x, y, bmp_coracao, 7, 6, true); }

// Arco de circunferência de 'de' a 'ate' graus (0° = direita, 90° = para baixo)
static void arco(int cx, int cy, float r, int de, int ate, bool cor){
    for (int a = de; a <= ate; a += 4) {
        float rad = a * PI_F / 180.0f;
        oled_pixel(cx + (int)lroundf(r * cosf(rad)), cy + (int)lroundf(r * sinf(rad)), cor);
    }
}

// ---------------- carinhas ----------------

void desenho_carinha(int cx, int cy, int r, expressao_t expressao, uint32_t quadro){
    oled_circulo_cheio(cx, cy, r, false);   // apaga o fundo
    oled_circulo(cx, cy, r, true);

    int ex  = r / 3;                 // distância dos olhos ao centro
    int ey  = cy - r / 4;
    int er  = r >= 12 ? 2 : 1;       // raio dos olhos
    bool piscou = (quadro % 45) < 2; // pisca rapidinho de vez em quando

    // ---- olhos ----
    switch (expressao) {
    case CARA_DORMINDO:
        for (int lado = -1; lado <= 1; lado += 2) {
            arco(cx + lado * ex, ey - 1, er + 1, 20, 160, true);   // pálpebra fechada (curva para baixo)
        }
        break;
    case CARA_SORRISAO:
        for (int lado = -1; lado <= 1; lado += 2) {               // olhos "^ ^"
            int x = cx + lado * ex;
            oled_linha(x - er - 1, ey + 1, x, ey - er, true);
            oled_linha(x, ey - er, x + er + 1, ey + 1, true);
        }
        break;
    case CARA_APAIXONADA:
        for (int lado = -1; lado <= 1; lado += 2) {
            oled_bitmap(cx + lado * ex - 2, ey - 2, bmp_coracao_mini, 5, 5, true);
        }
        break;
    case CARA_SURPRESA:
        for (int lado = -1; lado <= 1; lado += 2) {
            oled_circulo(cx + lado * ex, ey, er + 1, true);
            oled_pixel(cx + lado * ex, ey, true);
        }
        break;
    case CARA_PISCANDO:
        oled_circulo_cheio(cx - ex, ey, er, true);
        oled_linha_h(cx + ex - er - 1, ey, 2 * er + 3, true);
        break;
    default:   // feliz, triste, concentrada
        for (int lado = -1; lado <= 1; lado += 2) {
            if (piscou) oled_linha_h(cx + lado * ex - er, ey, 2 * er + 1, true);
            else        oled_circulo_cheio(cx + lado * ex, ey, er, true);
        }
        break;
    }

    // ---- boca e detalhes ----
    float rb = r * 0.5f;
    switch (expressao) {
    case CARA_FELIZ:
    case CARA_APAIXONADA:
    case CARA_PISCANDO:
        arco(cx, cy, rb, 25, 155, true);
        break;
    case CARA_SORRISAO:
        for (int dy = 0; dy <= (int)rb; dy++) {                   // meia-lua cheia
            int meia = (int)sqrtf(rb * rb - dy * dy);
            oled_linha_h(cx - meia, cy + r / 8 + dy, 2 * meia + 1, true);
        }
        break;
    case CARA_TRISTE: {
        arco(cx, cy + (int)(r * 0.8f), r * 0.4f, 205, 335, true);
        int y_lagrima = ey + er + 2 + (int)(quadro % 8);         // lágrima escorrendo
        if (y_lagrima < cy + r - 2) {
            oled_pixel(cx - ex, y_lagrima, true);
            oled_pixel(cx - ex, y_lagrima + 1, true);
        }
        break;
    }
    case CARA_DORMINDO: {
        int rr = (quadro / 5) % 2 ? 2 : 1;                       // boquinha "respirando"
        oled_circulo(cx, cy + r / 2, rr, true);
        break;
    }
    case CARA_CONCENTRADA: {
        oled_linha_h(cx - r / 4, cy + r / 2, r / 2 + 1, true);
        int gx = cx + (int)(r * 0.75f), gy = cy - r / 2 + (int)((quadro / 3) % 3);
        oled_bitmap(gx, gy, bmp_gota, 5, 7, true);              // gotinha de suor
        break;
    }
    case CARA_SURPRESA:
        oled_circulo(cx, cy + r / 2, r / 6 + 1, true);
        break;
    }
}

// ---------------- xícara ----------------

void desenho_xicara(int x, int y, int nivel_pct, bool vapor, uint32_t quadro){
    // Alça (dois círculos = traço grosso)
    oled_circulo(x + 24, y + 15, 4, true);
    oled_circulo(x + 24, y + 15, 3, true);

    // Interior apagado (cobre o pedaço da alça que ficou dentro)
    oled_retangulo_cheio(x + 1, y + 10, 20, 14, false);

    // Corpo: borda, laterais e fundo arredondado
    oled_linha_h(x, y + 9, 22, true);
    oled_linha_v(x, y + 9, 13, true);
    oled_linha_v(x + 21, y + 9, 13, true);
    oled_linha(x, y + 21, x + 3, y + 24, true);
    oled_linha(x + 21, y + 21, x + 18, y + 24, true);
    oled_linha_h(x + 3, y + 24, 16, true);

    // Café dentro, do fundo para cima (14 linhas úteis)
    if (nivel_pct > 0) {
        if (nivel_pct > 100) nivel_pct = 100;
        int linhas = (14 * nivel_pct + 99) / 100;
        for (int k = 0; k < linhas; k++) {
            int yy = y + 23 - k;
            int recuo = yy > y + 21 ? yy - (y + 21) : 0;
            oled_linha_h(x + 1 + recuo, yy, 20 - 2 * recuo, true);
        }
        // superfície com "crema" ondulando
        int topo = y + 23 - linhas;
        for (int i = 2; i < 20; i += 3) {
            oled_pixel(x + i + (int)(quadro % 3), topo, true);
        }
    }

    // Pires
    oled_linha_h(x - 4, y + 26, 30, true);
    oled_linha_h(x - 2, y + 27, 26, true);

    // Fumacinha subindo
    if (vapor) {
        for (int col = 0; col < 3; col++) {
            int cx = x + 5 + col * 6;
            for (int dy = 0; dy < 8; dy++) {
                if ((dy + col) % 4 == 3) continue;   // falhas: parece fumaça
                oled_pixel(cx + onda[(dy + quadro + col * 3) % 8], y + 7 - dy, true);
            }
        }
    }
}

void desenho_gotejando(int x, int y_bico, int y_fim, uint32_t quadro, int intensidade){
    // Bico (saída de café da máquina)
    oled_retangulo_cheio(x - 5, y_bico - 4, 11, 3, true);
    oled_retangulo_cheio(x - 2, y_bico - 1, 5, 2, true);

    int altura = y_fim - y_bico - 2;
    if (altura <= 0) return;
    if (intensidade >= 4) {
        // vazão alta: fio contínuo de café
        for (int yy = y_bico + 1; yy < y_fim; yy++) {
            if ((yy + quadro) % 7 != 0) oled_pixel(x, yy, true);
        }
        return;
    }
    for (int k = 0; k <= intensidade; k++) {
        int yy = y_bico + 2 + (int)((quadro * 3 + k * altura / (intensidade + 1)) % altura);
        oled_pixel(x, yy, true);
        oled_pixel(x, yy + 1, true);
    }
}

// ---------------- instrumentos ----------------

void desenho_termometro(int x, int y, int h, int pct){
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    int tubo = h - 8;
    oled_retangulo_arredondado(x, y, 7, tubo, true);
    oled_circulo_cheio(x + 3, y + h - 5, 4, true);
    int util = tubo - 3;
    int cheio = util * pct / 100;
    oled_retangulo_cheio(x + 2, y + tubo - cheio - 1, 3, cheio + 2, true);
    for (int marca = y + 3; marca < y + tubo - 2; marca += 5) {
        oled_linha_h(x + 8, marca, 2, true);
    }
}

void desenho_barra(int x, int y, int largura, int altura, int pct){
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    oled_retangulo(x, y, largura, altura, true);
    int cheio = (largura - 4) * pct / 100;
    oled_retangulo_cheio(x + 2, y + 2, cheio, altura - 4, true);
}

void desenho_manometro(int cx, int cy, int r, int valor, int maximo){
    if (valor > maximo) valor = maximo;
    if (valor < 0) valor = 0;
    arco(cx, cy, r, 180, 360, true);
    for (int a = 180; a <= 360; a += 30) {               // marcas
        float rad = a * PI_F / 180.0f;
        oled_linha(cx + (int)(0.8f * r * cosf(rad)), cy + (int)(0.8f * r * sinf(rad)),
                   cx + (int)(r * cosf(rad)),        cy + (int)(r * sinf(rad)), true);
    }
    float rad = (180.0f + 180.0f * valor / maximo) * PI_F / 180.0f;   // ponteiro
    oled_linha(cx, cy, cx + (int)(0.7f * r * cosf(rad)), cy + (int)(0.7f * r * sinf(rad)), true);
    oled_circulo_cheio(cx, cy, 2, true);
    oled_linha_h(cx - r, cy, 2 * r + 1, true);
}

void desenho_zzz(int x, int y, uint32_t quadro){
    for (int i = 0; i < 2; i++) {
        int fase = (int)((quadro / 2 + i * 10) % 20);    // cada "z" sobe e some
        int escala = fase > 10 ? 2 : 1;
        oled_texto(x + fase / 2, y + 12 - fase, "z", escala, true);
    }
}

void desenho_tanque(int x, int y, int largura, int altura, int pct, uint32_t quadro){
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    oled_retangulo(x, y, largura, altura, true);
    int util  = altura - 4;
    int cheio = util * pct / 100;
    int topo  = y + 2 + util - cheio;
    for (int yy = topo; yy < y + altura - 2; yy++) {
        // água "pontilhada" para não parecer café
        for (int xx = x + 2; xx < x + largura - 2; xx++) {
            if (yy == topo || ((xx + yy) % 2 == 0)) oled_pixel(xx, yy, true);
        }
    }
    if (cheio > 2) {   // ondinha na superfície
        for (int xx = x + 2; xx < x + largura - 2; xx++) {
            oled_pixel(xx, topo - 1 + ((xx + (int)quadro) % 4 == 0 ? 0 : 1), true);
        }
    }
}
