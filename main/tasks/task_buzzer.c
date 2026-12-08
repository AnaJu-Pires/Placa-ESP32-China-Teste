/*
 * task_buzzer - Buzzer ativo BZ1
 * Aperiódica: fica bloqueada na fila até alguma task pedir um bipe.
 * Ao iniciar dá 2 bipes (autoteste). Botões e chave pedem bipes para confirmar a leitura.
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "tarefas.h"
#include "buzzer.h"

#define TAMANHO_FILA_BIPES  8
#define PAUSA_ENTRE_BIPES_MS 80

typedef struct {
    uint8_t  quantidade;
    uint16_t duracao_ms;
} pedido_bipe_t;

static QueueHandle_t xFilaBipes = NULL;

void buzzer_fila_criar(void){
    xFilaBipes = xQueueCreate(TAMANHO_FILA_BIPES, sizeof(pedido_bipe_t));
}

void buzzer_pedir_bipe(uint8_t quantidade, uint16_t duracao_ms){
    pedido_bipe_t pedido = { .quantidade = quantidade, .duracao_ms = duracao_ms };
    if (xFilaBipes != NULL) {
        xQueueSend(xFilaBipes, &pedido, 0);   // não bloqueia quem pediu
    }
}

void task_buzzer(void *pvParameters){
    pedido_bipe_t pedido;

    printf("[task_buzzer] Autoteste: 2 bipes\n");
    buzzer_pedir_bipe(2, 150);

    while (1) {
        if (xQueueReceive(xFilaBipes, &pedido, portMAX_DELAY) == pdTRUE) {
            for (int i = 0; i < pedido.quantidade; i++) {
                buzzer_definir(true);
                vTaskDelay(pdMS_TO_TICKS(pedido.duracao_ms));
                buzzer_definir(false);
                vTaskDelay(pdMS_TO_TICKS(PAUSA_ENTRE_BIPES_MS));
            }
        }
    }
}
