/*
 * task_leds - LEDs D2, D3 e D4
 * Ao iniciar faz o autoteste: cada LED sozinho, depois os três juntos.
 * Depois, conforme o modo (trocado pelo BT2):
 *   BARRA      -> barra de 3 LEDs proporcional ao potenciômetro
 *                 (0-32 % = LED1 | 33-65 % = LED1+LED2 | 66-100 % = os três)
 *   SEQUENCIAL -> LED1 -> LED2 -> LED3, 300 ms cada
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "estado_placa.h"
#include "leds.h"

#define AUTOTESTE_LED_MS      400
#define PERIODO_LEDS_MS       50
#define PASSO_SEQUENCIAL_MS   300

static void autoteste_leds(void){
    for (int i = 0; i < LEDS_QTD; i++) {
        leds_mascara(1 << i);
        printf("[task_leds] Autoteste: LED%d aceso\n", i + 1);
        vTaskDelay(pdMS_TO_TICKS(AUTOTESTE_LED_MS));
    }
    leds_mascara(0x07);
    printf("[task_leds] Autoteste: os 3 LEDs acesos\n");
    vTaskDelay(pdMS_TO_TICKS(AUTOTESTE_LED_MS));
    leds_apagar_todos();
}

void task_leds(void *pvParameters){
    autoteste_leds();

    int passo = 0;
    int tempo_passo_ms = 0;

    while (1) {
        estado_bloquear();
        modo_leds_t modo = estado()->modo_leds;
        int pot_pct      = estado()->pot_pct;
        estado_liberar();

        if (modo == MODO_LEDS_BARRA) {
            uint8_t mascara;
            if (pot_pct < 33) {
                mascara = 0x01;
            } else if (pot_pct < 66) {
                mascara = 0x03;
            } else {
                mascara = 0x07;
            }
            leds_mascara(mascara);
            passo = 0;
            tempo_passo_ms = 0;
        } else {
            leds_mascara(1 << passo);
            tempo_passo_ms += PERIODO_LEDS_MS;
            if (tempo_passo_ms >= PASSO_SEQUENCIAL_MS) {
                tempo_passo_ms = 0;
                passo = (passo + 1) % LEDS_QTD;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(PERIODO_LEDS_MS));
    }
}
