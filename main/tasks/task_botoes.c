/*
 * task_botoes - Monitora SW1 (BT1), SW2 (BT2) e a chave DIP SW3
 * Periódica: 20 ms, com detecção de borda de descida e debounce por software.
 *   BT1   -> liga/desliga o relé K1
 *   BT2   -> troca o modo dos LEDs (barra do potenciômetro <-> sequencial)
 *   Chave -> habilita (ON) ou desabilita (OFF) o PWM da carga no J5
 * Cada ação gera um bipe, para confirmar que o botão foi lido.
 */
#include <stdio.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "estado_placa.h"
#include "botoes.h"

#define POLLING_BOTOES_MS  20
#define DEBOUNCE_DELAY_MS  50

void task_botoes(void *pvParameters){
    bool bt1_anterior   = false;
    bool bt2_anterior   = false;
    bool chave_anterior = chave_ligada();

    estado_bloquear();
    estado()->chave_ligada = chave_anterior;
    estado_liberar();
    printf("[task_botoes] Chave DIP inicial: %s\n", chave_anterior ? "ON" : "OFF");

    while (1) {
        bool bt1   = botao1_pressionado();
        bool bt2   = botao2_pressionado();
        bool chave = chave_ligada();

        // Botão 1: borda de pressionamento (solto -> apertado) com debounce
        if (!bt1_anterior && bt1) {
            vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_DELAY_MS));
            if (botao1_pressionado()) {
                estado_bloquear();
                estado()->bt1_contagem++;
                estado()->rele_ligado = !estado()->rele_ligado;
                bool rele = estado()->rele_ligado;
                uint32_t n = estado()->bt1_contagem;
                estado_liberar();
                printf("[task_botoes] BT1 pressionado (%lu) -> rele %s\n",
                       (unsigned long)n, rele ? "LIGADO" : "DESLIGADO");
                buzzer_pedir_bipe(1, 60);
            }
        }

        // Botão 2: troca o modo dos LEDs
        if (!bt2_anterior && bt2) {
            vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_DELAY_MS));
            if (botao2_pressionado()) {
                estado_bloquear();
                estado()->bt2_contagem++;
                estado()->modo_leds = (estado()->modo_leds == MODO_LEDS_BARRA) ?
                                      MODO_LEDS_SEQUENCIAL : MODO_LEDS_BARRA;
                modo_leds_t modo = estado()->modo_leds;
                uint32_t n = estado()->bt2_contagem;
                estado_liberar();
                printf("[task_botoes] BT2 pressionado (%lu) -> LEDs em modo %s\n",
                       (unsigned long)n, modo == MODO_LEDS_BARRA ? "BARRA" : "SEQUENCIAL");
                buzzer_pedir_bipe(1, 60);
            }
        }

        // Chave DIP: qualquer mudança de posição
        if (chave != chave_anterior) {
            vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_DELAY_MS));
            chave = chave_ligada();
            if (chave != chave_anterior) {
                printf("[task_botoes] Chave DIP -> %s (PWM da carga %s)\n",
                       chave ? "ON" : "OFF", chave ? "habilitado" : "desabilitado");
                buzzer_pedir_bipe(2, 40);
            }
        }

        estado_bloquear();
        estado()->bt1_pressionado = bt1;
        estado()->bt2_pressionado = bt2;
        estado()->chave_ligada    = chave;
        estado_liberar();

        bt1_anterior   = bt1;
        bt2_anterior   = bt2;
        chave_anterior = chave;
        vTaskDelay(pdMS_TO_TICKS(POLLING_BOTOES_MS));
    }
}
