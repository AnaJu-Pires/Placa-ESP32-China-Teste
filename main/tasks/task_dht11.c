/*
 * task_dht11 - Sensor DHT11 (U2)
 * Periódica: 2 s (o DHT11 não aceita leituras com menos de 1 s de intervalo).
 * Conta leituras boas e falhas (sem resposta ou checksum errado).
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "estado_placa.h"
#include "dht11.h"

#define PERIODO_DHT11_MS        2000
#define AQUECIMENTO_DHT11_MS    1500   // tempo para o sensor estabilizar após energizar

void task_dht11(void *pvParameters){
    int temperatura = 0;
    int umidade = 0;

    vTaskDelay(pdMS_TO_TICKS(AQUECIMENTO_DHT11_MS));
    TickType_t xUltimoDespertar = xTaskGetTickCount();

    while (1) {
        esp_err_t err = dht11_ler(&temperatura, &umidade);

        estado_bloquear();
        if (err == ESP_OK) {
            estado()->dht_valido      = true;
            estado()->dht_temperatura = temperatura;
            estado()->dht_umidade     = umidade;
            estado()->dht_leituras_ok++;
        } else {
            estado()->dht_valido = false;
            estado()->dht_falhas++;
        }
        estado_liberar();

        if (err != ESP_OK) {
            printf("[task_dht11] Falha na leitura: %s\n",
                   err == ESP_ERR_INVALID_CRC ? "checksum invalido" : "sensor nao respondeu");
        }
        xTaskDelayUntil(&xUltimoDespertar, pdMS_TO_TICKS(PERIODO_DHT11_MS));
    }
}
