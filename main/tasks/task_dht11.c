/*
 * task_dht11 - sensor U2 (GPIO25)
 * Periódica: 2 s (o DHT11 não aceita leituras mais rápidas que 1 s).
 * A temperatura ambiente é a temperatura inicial da água/bloco quando a cafeteira
 * começa a aquecer fria, e é para onde o bloco esfria quando desligada (task_aquecedor).
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "dht11.h"

#define PERIODO_DHT_MS   2000
#define TENTATIVAS       3

void task_dht11(void *pvParameters){
    vTaskDelay(pdMS_TO_TICKS(1200));   // o DHT11 precisa de ~1 s depois de energizado
    bool primeira = true;

    while (1) {
        int temp = 0, umid = 0;
        esp_err_t err = ESP_FAIL;
        for (int i = 0; i < TENTATIVAS && err != ESP_OK; i++) {
            err = dht11_ler(&temp, &umid);
            if (err != ESP_OK) {
                vTaskDelay(pdMS_TO_TICKS(1100));
            }
        }

        cafeteira_bloquear();
        if (err == ESP_OK) {
            cafeteira()->dht_valido      = true;
            cafeteira()->temp_ambiente_c = temp;
            cafeteira()->umidade_pct     = umid;
        } else {
            cafeteira()->dht_falhas++;
        }
        cafeteira_liberar();

        if (primeira) {
            primeira = false;
            if (err == ESP_OK) {
                printf("[task_dht11] Ambiente: %d C, %d %% UR (base da agua fria)\n", temp, umid);
            } else {
                printf("[task_dht11] DHT11 nao respondeu (%s): usando 25 C\n",
                       esp_err_to_name(err));
            }
        }
        vTaskDelay(pdMS_TO_TICKS(PERIODO_DHT_MS));
    }
}
