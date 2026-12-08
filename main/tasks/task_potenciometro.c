/*
 * task_potenciometro - Aquisição do potenciômetro RV1 (ADC1_CH6 / GPIO34)
 * Periódica: 100 ms (xTaskDelayUntil para não acumular atraso).
 * Valida: ADC, trilha do cursor do RV1 e alimentação de 3,3 V do potenciômetro.
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "estado_placa.h"
#include "potenciometro.h"

#define PERIODO_POT_MS  100

void task_potenciometro(void *pvParameters){
    TickType_t xUltimoDespertar = xTaskGetTickCount();
    int bruto = 0;
    int mv = 0;

    while (1) {
        if (potenciometro_ler(&bruto, &mv) == ESP_OK) {
            estado_bloquear();
            estado()->pot_bruto = bruto;
            estado()->pot_mv    = mv;
            estado()->pot_pct   = (bruto * 100) / POT_VALOR_MAXIMO;
            estado_liberar();
        } else {
            printf("[task_potenciometro] ERRO na leitura do ADC\n");
        }
        xTaskDelayUntil(&xUltimoDespertar, pdMS_TO_TICKS(PERIODO_POT_MS));
    }
}
