/*
 * task_potenciometro - RV1 no ADC1 canal 6 (GPIO34)
 * Periódica: 50 ms. Faz a média de 16 leituras descartando a menor e a maior
 * (o ADC do ESP32 é ruidoso) e publica o valor no estado.
 * Quem usa: task_maquina (receita, vazão durante o preparo, quantidade na manutenção).
 */
#include <limits.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "config_cafeteira.h"
#include "potenciometro.h"

#define PERIODO_POT_MS  50

void task_potenciometro(void *pvParameters){
    TickType_t xUltimoAcordar = xTaskGetTickCount();
    while (1) {
        int soma = 0, menor = INT_MAX, maior = INT_MIN, validas = 0;
        for (int i = 0; i < AMOSTRAS_ADC; i++) {
            int bruto, mv;
            if (potenciometro_ler(&bruto, &mv) == ESP_OK) {
                soma += bruto;
                if (bruto < menor) menor = bruto;
                if (bruto > maior) maior = bruto;
                validas++;
            }
        }
        if (validas > 2) {
            int media = (soma - menor - maior) / (validas - 2);
            cafeteira_bloquear();
            cafeteira()->pot_bruto = media;
            cafeteira()->pot_pct   = media * 100 / (POT_ESCALA - 1);
            cafeteira_liberar();
        }
        vTaskDelayUntil(&xUltimoAcordar, pdMS_TO_TICKS(PERIODO_POT_MS));
    }
}
