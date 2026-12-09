/*
 * task_aquecedor - bloco simulado + termostato no rele K1 (GPIO19)
 * periodica 100ms, prioridade 2
 *
 * n tem sensor na agua, entao a temp do bloco é calculada (Euler, dt = 0,1s):
 *   dT/dt = AQUECE*rele - PERDA*(T - T_amb) - AGUA_RESFRIA*vazao
 * T_amb vem do DHT11. rele = resistencia, c/ histerese (liga < 84C, desliga em 86C)
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "config_cafeteira.h"
#include "rele.h"

#define PERIODO_AQUECEDOR_MS  100
#define DT_S                  (PERIODO_AQUECEDOR_MS / 1000.0f)

void task_aquecedor(void *pvParameters){
    bool  rele = false;
    bool  temp_inicializada = false;   // bloco comeca = ambiente
    bool  pedido_anterior = false;

    TickType_t xUltimoAcordar = xTaskGetTickCount();
    while (1) {
        cafeteira_bloquear();
        cafeteira_t *c = cafeteira();

        float amb = c->dht_valido ? (float)c->temp_ambiente_c : TEMP_PADRAO_C;
        if (!temp_inicializada && c->dht_valido) {
            temp_inicializada = true;
            if (!c->aquecimento_pedido) {
                c->temp_bloco_c   = amb;   // acabou de ligar: bloco = ambiente
                c->temp_inicial_c = amb;
            }
        }
        float t = c->temp_bloco_c;

        // comecou a aquecer: guarda temp inicial (p/ o OLED)
        if (c->aquecimento_pedido && !pedido_anterior) {
            c->temp_inicial_c = t;
        }
        pedido_anterior = c->aquecimento_pedido;

        // termostato c/ histerese
        if (!c->aquecimento_pedido) {
            rele = false;
        } else if (t >= TEMP_ALVO_C) {
            rele = false;
        } else if (t < TEMP_ALVO_C - HISTERESE_C || c->estado == EST_AQUECENDO) {
            rele = true;
        }

        // modelo termico
        float vazao = (c->estado == EST_PREPARANDO) ? c->vazao_ml_s : 0.0f;
        float dT = (rele ? AQUECE_C_POR_S : 0.0f)
                 - PERDA_POR_S * (t - amb)
                 - AGUA_RESFRIA_C_POR_ML * vazao;
        t += dT * DT_S;
        if (t < amb && !rele && vazao == 0.0f) t = amb;   // n fica abaixo do ambiente
        c->temp_bloco_c = t;
        c->rele_ligado  = rele;

        // estima qto falta p/ chegar no alvo
        if (c->aquecimento_pedido && t < TEMP_ALVO_C) {
            float media = (t + TEMP_ALVO_C) / 2.0f;
            float taxa  = AQUECE_C_POR_S - PERDA_POR_S * (media - amb);
            c->aquecimento_restante_s = (int)((TEMP_ALVO_C - t) / taxa + 0.99f);
        } else {
            c->aquecimento_restante_s = 0;
        }
        cafeteira_liberar();

        rele_definir(rele);   // GPIO fora do mutex
        vTaskDelayUntil(&xUltimoAcordar, pdMS_TO_TICKS(PERIODO_AQUECEDOR_MS));
    }
}
