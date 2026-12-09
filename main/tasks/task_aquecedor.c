/*
 * task_aquecedor - thermoblock simulado + termostato real no relé K1 (GPIO19)
 * Periódica: 100 ms.
 *
 * A placa não tem sensor de temperatura na água, então a temperatura do bloco é
 * calculada por um modelo físico simples (Euler, passo de 0,1 s):
 *
 *   dT/dt = AQUECE*rele - PERDA*(T - T_ambiente) - AGUA_RESFRIA*vazao
 *
 * - T_ambiente vem do DHT11: é a temperatura inicial da água fria e o valor para
 *   onde o bloco esfria quando a cafeteira fica desligada.
 * - O relé K1 é a "resistência": termostato com histerese (liga abaixo de 84 °C,
 *   desliga em 86 °C). Ao ligar fria, fica ligado direto até chegar no alvo.
 * - Durante o café, a água fria que passa esfria o bloco e o relé compensa.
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
    bool  temp_inicializada = false;   // o bloco começa igual ao ambiente do DHT11
    bool  pedido_anterior = false;

    TickType_t xUltimoAcordar = xTaskGetTickCount();
    while (1) {
        cafeteira_bloquear();
        cafeteira_t *c = cafeteira();

        float amb = c->dht_valido ? (float)c->temp_ambiente_c : TEMP_PADRAO_C;
        if (!temp_inicializada && c->dht_valido) {
            temp_inicializada = true;
            if (!c->aquecimento_pedido) {
                c->temp_bloco_c   = amb;   // placa acabou de ligar: bloco frio = ambiente
                c->temp_inicial_c = amb;
            }
        }
        float t = c->temp_bloco_c;

        // Começou a aquecer agora: guarda de onde partiu (mostrado no OLED)
        if (c->aquecimento_pedido && !pedido_anterior) {
            c->temp_inicial_c = t;
        }
        pedido_anterior = c->aquecimento_pedido;

        // Termostato com histerese
        if (!c->aquecimento_pedido) {
            rele = false;
        } else if (t >= TEMP_ALVO_C) {
            rele = false;
        } else if (t < TEMP_ALVO_C - HISTERESE_C || c->estado == EST_AQUECENDO) {
            rele = true;
        }

        // Modelo térmico
        float vazao = (c->estado == EST_PREPARANDO) ? c->vazao_ml_s : 0.0f;
        float dT = (rele ? AQUECE_C_POR_S : 0.0f)
                 - PERDA_POR_S * (t - amb)
                 - AGUA_RESFRIA_C_POR_ML * vazao;
        t += dT * DT_S;
        if (t < amb && !rele && vazao == 0.0f) t = amb;   // não esfria abaixo do ambiente
        c->temp_bloco_c = t;
        c->rele_ligado  = rele;

        // Estimativa do tempo que falta para o alvo (com a perda na temperatura média)
        if (c->aquecimento_pedido && t < TEMP_ALVO_C) {
            float media = (t + TEMP_ALVO_C) / 2.0f;
            float taxa  = AQUECE_C_POR_S - PERDA_POR_S * (media - amb);
            c->aquecimento_restante_s = (int)((TEMP_ALVO_C - t) / taxa + 0.99f);
        } else {
            c->aquecimento_restante_s = 0;
        }
        cafeteira_liberar();

        rele_definir(rele);   // fora do mutex: GPIO não precisa de proteção
        vTaskDelayUntil(&xUltimoAcordar, pdMS_TO_TICKS(PERIODO_AQUECEDOR_MS));
    }
}
