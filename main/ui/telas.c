/*
 * telas.c - uma função por tela do OLED 128x64. Recebem uma CÓPIA do estado
 * (feita pela task_oled com o mutex), então desenham sem segurar o mutex.
 *
 * Todas as telas seguem o mesmo gabarito:
 *
 *   y  0..8   BARRA DO TOPO   título à esquerda, chama + temperatura do bloco à direita
 *   y  9      linha
 *   y 11..52  CONTEÚDO        carinha sempre com raio 12, na coluna da esquerda
 *   y 54      linha
 *   y 56..63  RODAPÉ          dica dos botões; os avisos rápidos aparecem AQUI,
 *                             no lugar da dica, sem cobrir o conteúdo
 *
 * Texto: escala 1 (6x8) para informação, escala 2 (12x16) só para o número principal.
 */
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "telas.h"
#include "desenhos.h"
#include "oled.h"
#include "config_cafeteira.h"

// ---------------- gabarito ----------------
#define TOPO_LINHA_Y     9
#define CONTEUDO_Y       11      // primeira linha útil
#define CONTEUDO_FIM_Y   52      // última linha útil
#define RODAPE_LINHA_Y   54
#define RODAPE_TEXTO_Y   56
#define LINHA_PASSO      8       // espaçamento das linhas de texto
#define COLUNA_TEXTO_X   32      // texto ao lado da carinha
#define CARA_RAIO        12      // tamanho padrão de todas as carinhas
#define CARA_X           14      // posição padrão (coluna da esquerda)
#define CARA_Y           31

static int limitar(int v, int min, int max){ return v < min ? min : (v > max ? max : v); }

// y da linha n de texto na área de conteúdo (0 a 4)
static int linha_y(int n){ return CONTEUDO_Y + n * LINHA_PASSO; }

// Barra do topo: título à esquerda; à direita, texto extra (ex.: "2/6") ou a temperatura
static void topo(const cafeteira_t *c, const char *titulo, const char *direita, uint32_t quadro){
    char temp[16];
    oled_texto(0, 0, titulo, 1, true);
    if (direita == NULL) {
        snprintf(temp, sizeof(temp), "%d" OLED_GRAU "C", (int)(c->temp_bloco_c + 0.5f));
        direita = temp;
    }
    int largura = oled_texto_largura(direita, 1);
    oled_texto(OLED_LARGURA - largura, 0, direita, 1, true);
    if (c->rele_ligado) {
        icone_chama(OLED_LARGURA - largura - 8, 0, quadro);
    }
    oled_linha_h(0, TOPO_LINHA_Y, OLED_LARGURA, true);
}

// Rodapé: mostra o aviso rápido (invertido) se houver; senão, a dica da tela
static void rodape(const cafeteira_t *c, const char *dica){
    if (agora_ms() < c->aviso_ate_ms && c->aviso[0]) {
        oled_retangulo_cheio(0, RODAPE_LINHA_Y, OLED_LARGURA, OLED_ALTURA - RODAPE_LINHA_Y, true);
        oled_texto((OLED_LARGURA - oled_texto_largura(c->aviso, 1)) / 2, RODAPE_TEXTO_Y, c->aviso, 1, false);
        return;
    }
    oled_linha_h(0, RODAPE_LINHA_Y, OLED_LARGURA, true);
    if (dica && dica[0]) {
        oled_texto_centralizado(RODAPE_TEXTO_Y, dica, 1, true);
    }
}

static void carinha(expressao_t expressao, uint32_t quadro){
    desenho_carinha(CARA_X, CARA_Y, CARA_RAIO, expressao, quadro);
}

// ---------------- abertura ----------------

void tela_abertura(uint32_t quadro){
    int pct = limitar((int)quadro * 5, 0, 100);
    desenho_xicara(50, 0, pct, pct >= 60, quadro);
    oled_texto_centralizado(32, "CAFETEIRA", 2, true);
    oled_texto_centralizado(52, "FreeRTOS + ESP32", 1, true);
}

// ---------------- telas por estado ----------------

static void tela_desligada(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    bool eco = c->estado == EST_ECO;
    topo(c, eco ? "ECONOMIA" : "DESLIGADA", NULL, quadro);

    desenho_carinha(64, 28, CARA_RAIO, CARA_DORMINDO, quadro);
    desenho_zzz(78, 18, quadro);   // sobe de y=30 até y=11 (não invade a barra do topo)

    if (c->temp_bloco_c > c->temp_ambiente_c + 3) {
        snprintf(txt, sizeof(txt), "bloco esfriando");
    } else if (c->dht_valido) {
        snprintf(txt, sizeof(txt), "amb %d" OLED_GRAU "C  %d%% UR", c->temp_ambiente_c, c->umidade_pct);
    } else {
        snprintf(txt, sizeof(txt), "DHT11 sem leitura");
    }
    oled_texto_centralizado(linha_y(4) - 1, txt, 1, true);
    rodape(c, eco ? "Aperte um botao" : "Chave DIP: ligar");
}

static void tela_aquecendo(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    topo(c, "AQUECENDO", NULL, quadro);

    float faixa = TEMP_ALVO_C - c->temp_inicial_c;
    int pct = faixa > 0.5f ? (int)((c->temp_bloco_c - c->temp_inicial_c) * 100 / faixa) : 100;
    pct = limitar(pct, 0, 100);
    desenho_termometro(2, CONTEUDO_Y, CONTEUDO_FIM_Y - CONTEUDO_Y + 1, pct);

    snprintf(txt, sizeof(txt), "%d", (int)c->temp_bloco_c);
    int x = oled_texto(18, 13, txt, 2, true);
    oled_texto(x, 13, OLED_GRAU "C", 1, true);
    oled_texto(x, 21, "/86", 1, true);

    desenho_carinha(113, 24, CARA_RAIO, CARA_CONCENTRADA, quadro);
    desenho_barra(18, 33, 78, 7, pct);
    snprintf(txt, sizeof(txt), "faltam %ds", c->aquecimento_restante_s);
    oled_texto(18, 44, txt, 1, true);

    if (c->cafe_na_fila) {
        snprintf(txt, sizeof(txt), "Na fila: %s%s", cafe_nome(c->cafe), c->duplo ? " x2" : "");
    } else {
        snprintf(txt, sizeof(txt), "Agua inicial %d" OLED_GRAU "C %s", (int)(c->temp_inicial_c + 0.5f),
                 c->dht_valido ? "DHT" : "");
    }
    rodape(c, txt);
}

static void tela_pronta(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    topo(c, "PRONTA", NULL, quadro);

    // A carinha muda de humor conforme o estoque
    expressao_t cara = CARA_FELIZ;
    if (c->agua_ml < cafe_volume_ml(c->cafe) || c->capsulas < cafe_capsulas(c->cafe)) cara = CARA_TRISTE;
    else if ((quadro / 60) % 4 == 3)                                                   cara = CARA_PISCANDO;
    carinha(cara, quadro);

    oled_texto(COLUNA_TEXTO_X, linha_y(0), cafe_nome(c->cafe), 1, true);
    snprintf(txt, sizeof(txt), "%d", cafe_volume_ml(c->cafe));
    int x = oled_texto(COLUNA_TEXTO_X, 21, txt, 2, true);
    oled_texto(x + 1, 28, "mL", 1, true);
    snprintf(txt, sizeof(txt), "%.1f mL/s", cafe_vazao_ml_s(c->cafe));
    oled_texto(COLUNA_TEXTO_X, 37, txt, 1, true);

    int nivel = c->cafe == CAFE_AGUA_QUENTE ? 100 : 30 + c->cafe * 35;
    desenho_xicara(98, 11, nivel, true, quadro);

    // Seletor das 4 receitas (posição do potenciômetro)
    for (int i = 0; i < RECEITA_QTD; i++) {
        if (i == (int)c->cafe) oled_retangulo_cheio(92 + i * 9, 48, 7, 4, true);
        else                   oled_retangulo(92 + i * 9, 48, 7, 4, true);
    }

    // Estoque (na mesma linha do seletor, à esquerda)
    icone_gota(COLUNA_TEXTO_X, 46);
    snprintf(txt, sizeof(txt), "%d", c->agua_ml);
    x = oled_texto(COLUNA_TEXTO_X + 7, 46, txt, 1, true);
    icone_capsula(x + 3, 47, c->capsulas > 0);
    snprintf(txt, sizeof(txt), "%d", c->capsulas);
    oled_texto(x + 12, 46, txt, 1, true);

    if (c->inativo_restante_s <= 30) {
        snprintf(txt, sizeof(txt), "Economia em %ds", c->inativo_restante_s);
    } else {
        snprintf(txt, sizeof(txt), "BT2 cafe  BT1 info");
    }
    rodape(c, txt);
}

static void tela_preparando(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    snprintf(txt, sizeof(txt), "%s%s", cafe_nome(c->cafe), c->duplo ? " x2" : "");
    topo(c, txt, NULL, quadro);
    int pct = c->volume_alvo_ml ? (int)(c->volume_ml * 100 / c->volume_alvo_ml) : 0;

    // Xícara embaixo do bico, à esquerda (mesma posição nas duas fases)
    const int xic_x = 6, xic_y = 25, bico_x = 17, bico_y = 14;

    if (c->fase == FASE_PRESSURIZANDO) {
        desenho_gotejando(bico_x, bico_y, bico_y, quadro, 0);
        desenho_xicara(xic_x, xic_y, 0, false, quadro);
        oled_texto(40, linha_y(0), "Pressurizando", 1, true);
        desenho_manometro(84, 40, 17, c->pressao_bar, PRESSAO_MAX_BAR);
        snprintf(txt, sizeof(txt), "%d bar", c->pressao_bar);
        oled_texto(84 - oled_texto_largura(txt, 1) / 2, 44, txt, 1, true);
        snprintf(txt, sizeof(txt), "%ds  BT1 cancela", c->preparo_restante_s);
        rodape(c, txt);
        return;
    }

    // Extraindo: gotas proporcionais à vazão e xícara enchendo
    desenho_gotejando(bico_x, bico_y, xic_y + 9, quadro, (int)(c->vazao_ml_s * 1.5f));
    desenho_xicara(xic_x, xic_y, pct, false, quadro);

    snprintf(txt, sizeof(txt), "%d", (int)c->volume_ml);
    int x = oled_texto(40, 12, txt, 2, true);
    snprintf(txt, sizeof(txt), "/%dmL", c->volume_alvo_ml);
    oled_texto(x + 1, 19, txt, 1, true);

    snprintf(txt, sizeof(txt), "%.1f mL/s%s", c->vazao_ml_s, c->vazao_pelo_pot ? " POT" : "");
    oled_texto(40, 28, txt, 1, true);
    desenho_barra(40, 37, 86, 6, pct);
    snprintf(txt, sizeof(txt), "%ds %dbar %d%%", c->preparo_restante_s, c->pressao_bar, c->bomba_duty);
    oled_texto(40, 45, txt, 1, true);
    rodape(c, "BT1 cancela");
}

static void tela_cafe_pronto(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    topo(c, "CAFE PRONTO!", NULL, quadro);
    carinha(((quadro / 10) % 2) ? CARA_APAIXONADA : CARA_SORRISAO, quadro);

    desenho_xicara(46, 15, 100, true, quadro);
    int sobe = (int)(quadro % 12);                 // corações subindo da xícara
    icone_coracao(36, 40 - sobe);
    icone_coracao(78, 40 - (sobe + 6) % 12);

    snprintf(txt, sizeof(txt), "#%lu", (unsigned long)c->total_cafes);
    oled_texto(126 - oled_texto_largura(txt, 2), 15, txt, 2, true);
    oled_texto(126 - oled_texto_largura("cafe", 1), 34, "cafe", 1, true);
    rodape(c, "Aproveite!");
}

static void tela_erro(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    topo(c, "ERRO", NULL, quadro);
    carinha(CARA_TRISTE, quadro);
    int n = 0;
    oled_texto(COLUNA_TEXTO_X, linha_y(n++), "Faltou:", 1, true);
    if (c->motivos_erro & FALTA_AGUA) {
        snprintf(txt, sizeof(txt), "- agua %d/%dmL", c->agua_ml,
                 cafe_volume_ml(c->cafe) * (c->duplo ? 2 : 1));
        oled_texto(COLUNA_TEXTO_X, linha_y(n++), txt, 1, true);
    }
    if (c->motivos_erro & FALTA_CAPSULA) {
        snprintf(txt, sizeof(txt), "- capsulas %d/%d", c->capsulas,
                 cafe_capsulas(c->cafe) * (c->duplo ? 2 : 1));
        oled_texto(COLUNA_TEXTO_X, linha_y(n++), txt, 1, true);
    }
    if (c->motivos_erro & FALHA_NVS) {
        oled_texto(COLUNA_TEXTO_X, linha_y(n++), "- falha na flash", 1, true);
    }
    rodape(c, "BT1 3s: repor");
}

static void tela_manutencao(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    topo(c, "MANUTENCAO", NULL, quadro);
    bool agua = c->item_repor == REPOR_AGUA;
    if (agua) {
        desenho_tanque(2, CONTEUDO_Y, 22, CONTEUDO_FIM_Y - CONTEUDO_Y + 1,
                       c->agua_ml * 100 / AGUA_MAX_ML, quadro);
        snprintf(txt, sizeof(txt), "Tem %d/%dmL", c->agua_ml, AGUA_MAX_ML);
    } else {
        for (int i = 0; i < CAPSULAS_MAX; i++) {
            icone_capsula(9, 13 + i * 8, i < c->capsulas);
        }
        snprintf(txt, sizeof(txt), "Tem %d/%d", c->capsulas, CAPSULAS_MAX);
    }
    oled_texto(COLUNA_TEXTO_X, linha_y(0), agua ? "Repor AGUA" : "Repor CAPSULAS", 1, true);
    oled_texto(COLUNA_TEXTO_X, linha_y(1), txt, 1, true);
    if (c->opcao_repor > 0) {
        snprintf(txt, sizeof(txt), "+%d", c->opcao_repor);
        int x = oled_texto(COLUNA_TEXTO_X, 28, txt, 2, true);
        oled_texto(x + 2, 35, agua ? "mL" : "cap", 1, true);
        oled_texto(COLUNA_TEXTO_X, 45, "(POT escolhe)", 1, true);
    } else {
        oled_texto(COLUNA_TEXTO_X, 28, "CHEIO!", 2, true);
    }
    rodape(c, "BT2 ok  BT1 troca");
}

// ---------------- páginas de informação (BT1 curto) ----------------

static void topo_pagina(const cafeteira_t *c, const char *titulo, pagina_t pagina, uint32_t quadro){
    char num[16];
    snprintf(num, sizeof(num), "%d/%d", pagina + 1, PAG_QTD);
    topo(c, titulo, num, quadro);
}

static void pagina_ajuda(const cafeteira_t *c, uint32_t quadro){
    topo_pagina(c, "CONTROLES", PAG_AJUDA, quadro);
    oled_texto(0, linha_y(0), "DIP  liga/desliga", 1, true);
    oled_texto(0, linha_y(1), "POT  receita/vazao", 1, true);
    oled_texto(0, linha_y(2), "BT2  cafe (1,5s: x2)", 1, true);
    oled_texto(0, linha_y(3), "BT1  pagina/cancela", 1, true);
    oled_texto(0, linha_y(4), "BT1 3s  manutencao", 1, true);
    rodape(c, "BT1: proxima >");
}

static void pagina_estoque(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    topo_pagina(c, "ESTOQUE", PAG_ESTOQUE, quadro);
    desenho_tanque(2, CONTEUDO_Y, 22, CONTEUDO_FIM_Y - CONTEUDO_Y + 1,
                   c->agua_ml * 100 / AGUA_MAX_ML, quadro);
    snprintf(txt, sizeof(txt), "Agua %d/%dmL", c->agua_ml, AGUA_MAX_ML);
    oled_texto(COLUNA_TEXTO_X, linha_y(0), txt, 1, true);
    for (int i = 0; i < CAPSULAS_MAX; i++) {
        icone_capsula(COLUNA_TEXTO_X + i * 10, linha_y(1) + 1, i < c->capsulas);
    }
    oled_texto(COLUNA_TEXTO_X, linha_y(3), "Da para fazer:", 1, true);
    int r = c->agua_ml / RISTRETTO_ML, e = c->agua_ml / ESPRESSO_ML, l = c->agua_ml / LUNGO_ML;
    int a = c->agua_ml / AGUA_QUENTE_ML;   // água quente não gasta cápsula
    if (r > c->capsulas) r = c->capsulas;
    if (e > c->capsulas) e = c->capsulas;
    if (l > c->capsulas) l = c->capsulas;
    snprintf(txt, sizeof(txt), "R%d E%d L%d Agua%d", r % 10, e % 10, l % 10, a % 10);
    oled_texto(COLUNA_TEXTO_X, linha_y(4), txt, 1, true);
    rodape(c, "BT1: proxima >");
}

static void pagina_sensores(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    topo_pagina(c, "SENSORES", PAG_SENSORES, quadro);
    if (c->dht_valido) {
        snprintf(txt, sizeof(txt), "DHT11 %d" OLED_GRAU "C  %d%% UR", c->temp_ambiente_c, c->umidade_pct);
    } else {
        snprintf(txt, sizeof(txt), "DHT11 falhas: %lu", (unsigned long)c->dht_falhas);
    }
    oled_texto(0, linha_y(0), txt, 1, true);
    snprintf(txt, sizeof(txt), "Bloco %.1f" OLED_GRAU "C / %d", c->temp_bloco_c, (int)TEMP_ALVO_C);
    oled_texto(0, linha_y(1), txt, 1, true);
    snprintf(txt, sizeof(txt), "Rele K1 %s", c->rele_ligado ? "LIGADO" : "desligado");
    oled_texto(0, linha_y(2), txt, 1, true);
    snprintf(txt, sizeof(txt), "PWM J5 %d%%  POT %d%%", c->bomba_duty, c->pot_pct);
    oled_texto(0, linha_y(3), txt, 1, true);
    snprintf(txt, sizeof(txt), "Chave DIP %s", c->chave_geral ? "ON" : "OFF");
    oled_texto(0, linha_y(4), txt, 1, true);
    rodape(c, "BT1: proxima >");
}

static void pagina_estatisticas(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    topo_pagina(c, "NUMEROS", PAG_ESTATISTICAS, quadro);
    snprintf(txt, sizeof(txt), "Cafes feitos: %lu", (unsigned long)c->total_cafes);
    oled_texto(0, linha_y(0), txt, 1, true);
    snprintf(txt, sizeof(txt), "Agua usada: %lumL", (unsigned long)c->total_agua_ml);
    oled_texto(0, linha_y(1), txt, 1, true);
    int s = (int)((agora_ms() - c->ligada_desde_ms) / 1000);
    snprintf(txt, sizeof(txt), "Ligada ha %dm%02ds", s / 60, s % 60);
    oled_texto(0, linha_y(2), txt, 1, true);
    snprintf(txt, sizeof(txt), "Economia em %ds", c->inativo_restante_s);
    oled_texto(0, linha_y(3), txt, 1, true);
    snprintf(txt, sizeof(txt), "UART tx %lu  cmd %lu", (unsigned long)c->uart_linhas_enviadas,
             (unsigned long)c->uart_comandos);
    oled_texto(0, linha_y(4), txt, 1, true);
    rodape(c, "BT1: proxima >");
}

static void pagina_rtos(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    topo_pagina(c, "FreeRTOS", PAG_RTOS, quadro);
    snprintf(txt, sizeof(txt), "Tasks %u  Tick %dHz", (unsigned)uxTaskGetNumberOfTasks(),
             configTICK_RATE_HZ);
    oled_texto(0, linha_y(0), txt, 1, true);
    snprintf(txt, sizeof(txt), "Heap livre %luB", (unsigned long)esp_get_free_heap_size());
    oled_texto(0, linha_y(1), txt, 1, true);
    snprintf(txt, sizeof(txt), "Heap minimo %luB", (unsigned long)esp_get_minimum_free_heap_size());
    oled_texto(0, linha_y(2), txt, 1, true);
    int s = (int)(agora_ms() / 1000);
    snprintf(txt, sizeof(txt), "Uptime %02d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
    oled_texto(0, linha_y(3), txt, 1, true);
    snprintf(txt, sizeof(txt), "Pilha OLED %uB", (unsigned)uxTaskGetStackHighWaterMark(NULL));
    oled_texto(0, linha_y(4), txt, 1, true);
    rodape(c, "BT1: volta ao inicio");
}

// ---------------- ponto de entrada ----------------

void telas_desenhar(const cafeteira_t *c, uint32_t quadro){
    oled_limpar();

    bool mostra_pagina = c->pagina != PAG_PRINCIPAL &&
                         (c->estado == EST_PRONTA || c->estado == EST_AQUECENDO ||
                          c->estado == EST_ERRO);
    if (mostra_pagina) {
        switch (c->pagina) {
        case PAG_AJUDA:        pagina_ajuda(c, quadro); break;
        case PAG_ESTOQUE:      pagina_estoque(c, quadro); break;
        case PAG_SENSORES:     pagina_sensores(c, quadro); break;
        case PAG_ESTATISTICAS: pagina_estatisticas(c, quadro); break;
        case PAG_RTOS:         pagina_rtos(c, quadro); break;
        default: break;
        }
        return;
    }

    switch (c->estado) {
    case EST_DESLIGADA:
    case EST_ECO:         tela_desligada(c, quadro); break;
    case EST_AQUECENDO:   tela_aquecendo(c, quadro); break;
    case EST_PRONTA:      tela_pronta(c, quadro); break;
    case EST_PREPARANDO:  tela_preparando(c, quadro); break;
    case EST_CAFE_PRONTO: tela_cafe_pronto(c, quadro); break;
    case EST_ERRO:        tela_erro(c, quadro); break;
    case EST_MANUTENCAO:  tela_manutencao(c, quadro); break;
    }
}
