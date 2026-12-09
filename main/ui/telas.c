/*
 * telas.c - uma função por tela do OLED 128x64. Recebem uma CÓPIA do estado
 * (feita pela task_oled com o mutex), então desenham sem segurar o mutex.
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

static int limitar(int v, int min, int max){ return v < min ? min : (v > max ? max : v); }

// Barra do topo: título à esquerda, temperatura do bloco e chama (relé ligado) à direita
static void barra_status(const cafeteira_t *c, const char *titulo, uint32_t quadro){
    char temp[16];
    oled_texto(0, 0, titulo, 1, true);
    snprintf(temp, sizeof(temp), "%d" OLED_GRAU "C", (int)(c->temp_bloco_c + 0.5f));
    int largura = oled_texto_largura(temp, 1);
    oled_texto(OLED_LARGURA - largura, 0, temp, 1, true);
    if (c->rele_ligado) {
        icone_chama(OLED_LARGURA - largura - 8, 0, quadro);
    }
    oled_linha_h(0, 9, OLED_LARGURA, true);
}

static void titulo_pagina(const char *titulo, int pagina){
    char num[16];
    oled_retangulo_cheio(0, 0, OLED_LARGURA, 9, true);
    oled_texto(2, 1, titulo, 1, false);
    snprintf(num, sizeof(num), "%d/%d", pagina + 1, PAG_QTD);
    oled_texto(OLED_LARGURA - oled_texto_largura(num, 1) - 2, 1, num, 1, false);
}

// ---------------- telas por estado ----------------

void tela_abertura(uint32_t quadro){
    int pct = limitar((int)quadro * 5, 0, 100);
    desenho_xicara(50, 0, pct, pct >= 60, quadro);
    oled_texto_centralizado(32, "CAFETEIRA", 2, true);
    oled_texto_centralizado(52, "FreeRTOS + ESP32", 1, true);
}

static void tela_desligada(const cafeteira_t *c, uint32_t quadro){
    char linha[40];
    desenho_carinha(64, 22, 16, CARA_DORMINDO, quadro);
    desenho_zzz(84, 2, quadro);
    if (c->estado == EST_ECO) {
        oled_texto(0, 0, "ECO", 1, true);
        oled_texto_centralizado(44, "Aperte um botao", 1, true);
    } else {
        oled_texto_centralizado(44, "Chave DIP: ligar", 1, true);
    }
    if (c->temp_bloco_c > c->temp_ambiente_c + 3) {
        snprintf(linha, sizeof(linha), "bloco %d" OLED_GRAU "C esfriando", (int)c->temp_bloco_c);
    } else if (c->dht_valido) {
        snprintf(linha, sizeof(linha), "amb %d" OLED_GRAU "C  %d%% UR", c->temp_ambiente_c, c->umidade_pct);
    } else {
        snprintf(linha, sizeof(linha), "DHT11 sem leitura");
    }
    oled_texto_centralizado(55, linha, 1, true);
}

static void tela_aquecendo(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    barra_status(c, "AQUECENDO", quadro);

    float faixa = TEMP_ALVO_C - c->temp_inicial_c;
    int pct = faixa > 0.5f ? (int)((c->temp_bloco_c - c->temp_inicial_c) * 100 / faixa) : 100;
    pct = limitar(pct, 0, 100);
    desenho_termometro(2, 12, 42, pct);

    snprintf(txt, sizeof(txt), "%d", (int)c->temp_bloco_c);
    int x = oled_texto(18, 13, txt, 2, true);
    oled_texto(x, 13, OLED_GRAU "C", 1, true);
    oled_texto(x, 21, "/86", 1, true);

    desenho_carinha(110, 25, 11, CARA_CONCENTRADA, quadro);
    desenho_barra(18, 33, 78, 7, pct);
    snprintf(txt, sizeof(txt), "faltam %ds", c->aquecimento_restante_s);
    oled_texto(18, 43, txt, 1, true);

    if (c->cafe_na_fila) {
        snprintf(txt, sizeof(txt), "fila: %s%s", cafe_nome(c->cafe), c->duplo ? " x2" : "");
    } else {
        snprintf(txt, sizeof(txt), "agua ini %d" OLED_GRAU "C %s", (int)(c->temp_inicial_c + 0.5f),
                 c->dht_valido ? "DHT11" : "(pad)");
    }
    oled_texto(0, 56, txt, 1, true);
}

static void tela_pronta(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    barra_status(c, "PRONTA", quadro);

    // A carinha muda de humor conforme o estoque
    expressao_t cara = CARA_FELIZ;
    if (c->agua_ml < cafe_volume_ml(c->cafe) || c->capsulas == 0) cara = CARA_TRISTE;
    else if ((quadro / 60) % 4 == 3)                               cara = CARA_PISCANDO;
    desenho_carinha(14, 31, 12, cara, quadro);

    oled_texto(32, 12, cafe_nome(c->cafe), 1, true);
    snprintf(txt, sizeof(txt), "%d", cafe_volume_ml(c->cafe));
    int x = oled_texto(32, 22, txt, 2, true);
    oled_texto(x + 1, 29, "mL", 1, true);
    snprintf(txt, sizeof(txt), "%.1f mL/s", cafe_vazao_ml_s(c->cafe));
    oled_texto(32, 40, txt, 1, true);

    int nivel = c->cafe == CAFE_AGUA_QUENTE ? 100 : 30 + c->cafe * 35;
    desenho_xicara(98, 12, nivel, true, quadro);

    // Seletor das 4 receitas (posição do potenciômetro)
    for (int i = 0; i < RECEITA_QTD; i++) {
        if (i == (int)c->cafe) oled_retangulo_cheio(92 + i * 9, 46, 7, 4, true);
        else                   oled_retangulo(92 + i * 9, 46, 7, 4, true);
    }

    icone_gota(0, 56);
    snprintf(txt, sizeof(txt), "%dmL", c->agua_ml);
    oled_texto(7, 56, txt, 1, true);
    icone_capsula(50, 57, c->capsulas > 0);
    snprintf(txt, sizeof(txt), "x%d", c->capsulas);
    oled_texto(59, 56, txt, 1, true);
    if (c->inativo_restante_s <= 30) {
        snprintf(txt, sizeof(txt), "zz%ds", c->inativo_restante_s);
    } else {
        snprintf(txt, sizeof(txt), "BT2=cafe");
    }
    oled_texto(OLED_LARGURA - oled_texto_largura(txt, 1), 56, txt, 1, true);
}

static void tela_preparando(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    snprintf(txt, sizeof(txt), "%s%s", cafe_nome(c->cafe), c->duplo ? " x2" : "");
    barra_status(c, txt, quadro);
    int pct = c->volume_alvo_ml ? (int)(c->volume_ml * 100 / c->volume_alvo_ml) : 0;

    if (c->fase == FASE_PRESSURIZANDO) {
        desenho_xicara(6, 34, 0, false, quadro);
        desenho_gotejando(17, 15, 15, quadro, 0);
        oled_texto(42, 12, "Pressurizando", 1, true);
        desenho_manometro(84, 42, 18, c->pressao_bar, PRESSAO_MAX_BAR);
        snprintf(txt, sizeof(txt), "%d bar", c->pressao_bar);
        oled_texto(66, 47, txt, 1, true);
        snprintf(txt, sizeof(txt), "faltam %ds", c->preparo_restante_s);
        oled_texto(42, 56, txt, 1, true);
        return;
    }

    // Extraindo: xícara enchendo e gotas proporcionais à vazão
    int intensidade = (int)(c->vazao_ml_s * 1.5f);
    desenho_gotejando(17, 15, 43, quadro, intensidade);
    desenho_xicara(6, 34, pct, false, quadro);

    snprintf(txt, sizeof(txt), "%d", (int)c->volume_ml);
    int x = oled_texto(42, 12, txt, 2, true);
    snprintf(txt, sizeof(txt), "/%dmL", c->volume_alvo_ml);
    oled_texto(x + 1, 19, txt, 1, true);

    snprintf(txt, sizeof(txt), "%.1f mL/s%s", c->vazao_ml_s, c->vazao_pelo_pot ? " POT" : "");
    oled_texto(42, 30, txt, 1, true);
    desenho_barra(42, 39, 84, 6, pct);
    snprintf(txt, sizeof(txt), "%ds | %d bar", c->preparo_restante_s, c->pressao_bar);
    oled_texto(42, 47, txt, 1, true);
    snprintf(txt, sizeof(txt), "PWM %d%% BT1=X", c->bomba_duty);
    oled_texto(42, 56, txt, 1, true);
}

static void tela_cafe_pronto(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    expressao_t cara = ((quadro / 10) % 2) ? CARA_APAIXONADA : CARA_SORRISAO;
    desenho_carinha(22, 26, 18, cara, quadro);
    oled_texto(46, 2, "PRONTO!", 2, true);
    desenho_xicara(82, 22, 100, true, quadro);
    // corações subindo da xícara
    int sobe = (int)(quadro % 12);
    icone_coracao(62 + (int)(quadro % 3), 34 - sobe);
    icone_coracao(114, 42 - (sobe + 6) % 12);
    snprintf(txt, sizeof(txt), "Cafe #%lu. Aproveite!", (unsigned long)c->total_cafes);
    oled_texto_centralizado(56, txt, 1, true);
}

static void tela_erro(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    barra_status(c, "ERRO", quadro);
    desenho_carinha(17, 33, 14, CARA_TRISTE, quadro);
    int y = 13;
    oled_texto(36, y, "Nao da p/ cafe:", 1, true);
    y += 10;
    if (c->motivos_erro & FALTA_AGUA) {
        snprintf(txt, sizeof(txt), "-agua %d/%dmL", c->agua_ml,
                 cafe_volume_ml(c->cafe) * (c->duplo ? 2 : 1));
        oled_texto(36, y, txt, 1, true);
        y += 9;
    }
    if (c->motivos_erro & FALTA_CAPSULA) {
        oled_texto(36, y, c->duplo ? "-faltam capsulas" : "-sem capsula", 1, true);
        y += 9;
    }
    if (c->motivos_erro & FALHA_NVS) {
        oled_texto(36, y, "-falha na flash", 1, true);
    }
    oled_texto(36, 56, "BT1 3s: repor", 1, true);
}

static void tela_manutencao(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    barra_status(c, "MANUTENCAO", quadro);
    bool agua = c->item_repor == REPOR_AGUA;
    if (agua) {
        desenho_tanque(4, 12, 22, 50, c->agua_ml * 100 / AGUA_MAX_ML, quadro);
        snprintf(txt, sizeof(txt), "%d/%dmL", c->agua_ml, AGUA_MAX_ML);
    } else {
        for (int i = 0; i < CAPSULAS_MAX; i++) {
            icone_capsula(10, 14 + i * 10, i < c->capsulas);
        }
        snprintf(txt, sizeof(txt), "%d/%d capsulas", c->capsulas, CAPSULAS_MAX);
    }
    oled_texto(32, 13, agua ? "> AGUA" : "> CAPSULAS", 1, true);
    oled_texto(32, 23, txt, 1, true);
    if (c->opcao_repor > 0) {
        snprintf(txt, sizeof(txt), "+%d", c->opcao_repor);
        int x = oled_texto(32, 33, txt, 2, true);
        oled_texto(x + 2, 40, agua ? "mL" : "cap", 1, true);
    } else {
        oled_texto(32, 33, "CHEIO!", 2, true);
    }
    oled_texto(32, 56, "BT2 ok BT1 troca", 1, true);
}

// ---------------- páginas de informação (BT2 segurado) ----------------

static void pagina_ajuda(void){
    titulo_pagina("CONTROLES", PAG_AJUDA);
    oled_texto(0, 11, "DIP: liga/desliga", 1, true);
    oled_texto(0, 20, "POT: receita/vazao", 1, true);
    oled_texto(0, 29, "BT2: fazer cafe", 1, true);
    oled_texto(0, 38, "BT2 1,5s: duplo x2", 1, true);
    oled_texto(0, 47, "BT1: pagina/cancela", 1, true);
    oled_texto(0, 56, "BT1 3s: manutencao", 1, true);
}

static void pagina_estoque(const cafeteira_t *c, uint32_t quadro){
    char txt[40];
    titulo_pagina("ESTOQUE", PAG_ESTOQUE);
    desenho_tanque(2, 12, 22, 51, c->agua_ml * 100 / AGUA_MAX_ML, quadro);
    snprintf(txt, sizeof(txt), "Agua %d/%dmL", c->agua_ml, AGUA_MAX_ML);
    oled_texto(30, 12, txt, 1, true);
    for (int i = 0; i < CAPSULAS_MAX; i++) {
        icone_capsula(30 + i * 10, 23, i < c->capsulas);
    }
    oled_texto(30, 33, "Da para fazer:", 1, true);
    int r = c->agua_ml / RISTRETTO_ML, e = c->agua_ml / ESPRESSO_ML, l = c->agua_ml / LUNGO_ML;
    int a = c->agua_ml / AGUA_QUENTE_ML;   // água quente não gasta cápsula
    if (r > c->capsulas) r = c->capsulas;
    if (e > c->capsulas) e = c->capsulas;
    if (l > c->capsulas) l = c->capsulas;
    snprintf(txt, sizeof(txt), "R%d E%d L%d Agua%d", r % 10, e % 10, l % 10, a % 10);
    oled_texto(30, 43, txt, 1, true);
    oled_texto(30, 55, "Repor: BT1 3s", 1, true);
}

static void pagina_sensores(const cafeteira_t *c){
    char txt[40];
    titulo_pagina("SENSORES", PAG_SENSORES);
    if (c->dht_valido) {
        snprintf(txt, sizeof(txt), "DHT11 %d" OLED_GRAU "C %d%%UR", c->temp_ambiente_c, c->umidade_pct);
    } else {
        snprintf(txt, sizeof(txt), "DHT11 falhas:%lu", (unsigned long)c->dht_falhas);
    }
    oled_texto(0, 11, txt, 1, true);
    snprintf(txt, sizeof(txt), "Bloco %.1f" OLED_GRAU "C/%d", c->temp_bloco_c, (int)TEMP_ALVO_C);
    oled_texto(0, 20, txt, 1, true);
    snprintf(txt, sizeof(txt), "Rele K1: %s", c->rele_ligado ? "LIGADO" : "desligado");
    oled_texto(0, 29, txt, 1, true);
    snprintf(txt, sizeof(txt), "PWM bomba J5: %d%%", c->bomba_duty);
    oled_texto(0, 38, txt, 1, true);
    snprintf(txt, sizeof(txt), "POT: %d%% (%d)", c->pot_pct, c->pot_bruto);
    oled_texto(0, 47, txt, 1, true);
    snprintf(txt, sizeof(txt), "Chave geral: %s", c->chave_geral ? "ON" : "OFF");
    oled_texto(0, 56, txt, 1, true);
}

static void pagina_estatisticas(const cafeteira_t *c){
    char txt[40];
    titulo_pagina("ESTATISTICAS", PAG_ESTATISTICAS);
    snprintf(txt, sizeof(txt), "Cafes feitos: %lu", (unsigned long)c->total_cafes);
    oled_texto(0, 11, txt, 1, true);
    snprintf(txt, sizeof(txt), "Agua usada: %lumL", (unsigned long)c->total_agua_ml);
    oled_texto(0, 20, txt, 1, true);
    if (c->estado != EST_DESLIGADA) {
        int s = (int)((agora_ms() - c->ligada_desde_ms) / 1000);
        snprintf(txt, sizeof(txt), "Ligada ha %dm%02ds", s / 60, s % 60);
    } else {
        snprintf(txt, sizeof(txt), "Maquina desligada");
    }
    oled_texto(0, 29, txt, 1, true);
    snprintf(txt, sizeof(txt), "Auto-off em %ds", c->inativo_restante_s);
    oled_texto(0, 38, txt, 1, true);
    snprintf(txt, sizeof(txt), "UART tx:%lu cmd:%lu", (unsigned long)c->uart_linhas_enviadas,
             (unsigned long)c->uart_comandos);
    oled_texto(0, 47, txt, 1, true);
    oled_texto(0, 56, "BT1: proxima pagina", 1, true);
}

static void pagina_rtos(uint32_t quadro){
    char txt[40];
    titulo_pagina("FreeRTOS", PAG_RTOS);
    snprintf(txt, sizeof(txt), "Tasks: %u", (unsigned)uxTaskGetNumberOfTasks());
    oled_texto(0, 11, txt, 1, true);
    snprintf(txt, sizeof(txt), "Heap livre: %luB", (unsigned long)esp_get_free_heap_size());
    oled_texto(0, 20, txt, 1, true);
    snprintf(txt, sizeof(txt), "Heap min: %luB", (unsigned long)esp_get_minimum_free_heap_size());
    oled_texto(0, 29, txt, 1, true);
    int s = (int)(agora_ms() / 1000);
    snprintf(txt, sizeof(txt), "Uptime %02d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
    oled_texto(0, 38, txt, 1, true);
    snprintf(txt, sizeof(txt), "Tick %dHz Quadro %lu", configTICK_RATE_HZ, (unsigned long)quadro);
    oled_texto(0, 47, txt, 1, true);
    snprintf(txt, sizeof(txt), "Pilha OLED: %uB", (unsigned)uxTaskGetStackHighWaterMark(NULL));
    oled_texto(0, 56, txt, 1, true);
}

// ---------------- ponto de entrada ----------------

void telas_desenhar(const cafeteira_t *c, uint32_t quadro){
    oled_limpar();

    bool mostra_pagina = c->pagina != PAG_PRINCIPAL &&
                         (c->estado == EST_PRONTA || c->estado == EST_AQUECENDO ||
                          c->estado == EST_ERRO);
    if (mostra_pagina) {
        switch (c->pagina) {
        case PAG_AJUDA:        pagina_ajuda(); break;
        case PAG_ESTOQUE:      pagina_estoque(c, quadro); break;
        case PAG_SENSORES:     pagina_sensores(c); break;
        case PAG_ESTATISTICAS: pagina_estatisticas(c); break;
        case PAG_RTOS:         pagina_rtos(quadro); break;
        default: break;
        }
    } else {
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

    // Aviso rápido no rodapé, em letras "invertidas" (fundo aceso)
    if (agora_ms() < c->aviso_ate_ms && c->aviso[0]) {
        oled_retangulo_cheio(0, 53, OLED_LARGURA, 11, true);
        oled_texto((OLED_LARGURA - oled_texto_largura(c->aviso, 1)) / 2, 55, c->aviso, 1, false);
    }
}
