/*
 * task_botoes - BT1, BT2 e chave DIP
 * periodica 10ms, prioridade 4 (a maior)
 * debounce por tempo + clique curto/longo -> manda evento na xFilaEventos
 * (quem decide o q cada evento faz é a task_maquina)
 */
#include <stdio.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "config_cafeteira.h"
#include "botoes.h"

#define PERIODO_BOTOES_MS  10

typedef struct {
    bool (*ler)(void);         // função do driver
    int64_t longo_ms;          // 0 = n tem longo
    tipo_evento_t evt_clique;
    tipo_evento_t evt_longo;
    bool    bruto;
    bool    estavel;
    bool    longo_enviado;
    int64_t mudou_em;
    int64_t apertou_em;
} botao_t;

// debounce: true qdo o nivel estavel mudou
static bool debounce(botao_t *b, int64_t agora){
    bool leitura = b->ler();
    if (leitura != b->bruto) {
        b->bruto    = leitura;
        b->mudou_em = agora;
    }
    if (leitura != b->estavel && agora - b->mudou_em >= DEBOUNCE_MS) {
        b->estavel = leitura;
        return true;
    }
    return false;
}

static void atualizar_botao(botao_t *b, int64_t agora){
    if (debounce(b, agora)) {
        if (b->estavel) {                         // acabou de apertar
            b->apertou_em    = agora;
            b->longo_enviado = false;
        } else if (!b->longo_enviado) {           // soltou antes = clique
            cafeteira_enviar_evento(b->evt_clique);
        }
    }
    if (b->estavel && b->longo_ms > 0 && !b->longo_enviado &&
        agora - b->apertou_em >= b->longo_ms) {
        b->longo_enviado = true;                  // segurou = longo
        cafeteira_enviar_evento(b->evt_longo);
    }
}

void task_botoes(void *pvParameters){
    int64_t agora = agora_ms();
    botao_t bt1 = { .ler = botao1_pressionado, .longo_ms = BT1_LONGO_MS,
                    .evt_clique = EVT_BT1_CLIQUE, .evt_longo = EVT_BT1_LONGO };
    botao_t bt2 = { .ler = botao2_pressionado, .longo_ms = BT2_LONGO_MS,
                    .evt_clique = EVT_BT2_CLIQUE, .evt_longo = EVT_BT2_LONGO };
    botao_t chave = { .ler = chave_ligada };

    // botao ja apertado no boot n conta
    botao_t *todos[] = { &bt1, &bt2, &chave };
    for (int i = 0; i < 3; i++) {
        todos[i]->bruto = todos[i]->estavel = todos[i]->ler();
        todos[i]->longo_enviado = true;
        todos[i]->mudou_em = agora;
    }

    cafeteira_bloquear();
    cafeteira()->chave_geral = chave.estavel;
    cafeteira_liberar();
    printf("[task_botoes] Chave geral (DIP) no boot: %s\n", chave.estavel ? "ON" : "OFF");
    if (chave.estavel) {
        cafeteira_enviar_evento(EVT_CHAVE_ON);   // DIP ja tava ON
    }

    TickType_t xUltimoAcordar = xTaskGetTickCount();
    while (1) {
        agora = agora_ms();
        atualizar_botao(&bt1, agora);
        atualizar_botao(&bt2, agora);

        if (debounce(&chave, agora)) {
            cafeteira_bloquear();
            cafeteira()->chave_geral = chave.estavel;
            cafeteira_liberar();
            cafeteira_enviar_evento(chave.estavel ? EVT_CHAVE_ON : EVT_CHAVE_OFF);
        }
        vTaskDelayUntil(&xUltimoAcordar, pdMS_TO_TICKS(PERIODO_BOTOES_MS));
    }
}
