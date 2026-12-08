/*
 * task_rele - Relé K1
 * Periódica: 50 ms. Aplica no hardware o estado pedido pelo BT1.
 */
#include <stdio.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "estado_placa.h"
#include "rele.h"

#define PERIODO_RELE_MS  50

void task_rele(void *pvParameters){
    bool aplicado = false;
    rele_definir(aplicado);

    while (1) {
        estado_bloquear();
        bool pedido = estado()->rele_ligado;
        estado_liberar();

        if (pedido != aplicado) {
            rele_definir(pedido);
            aplicado = pedido;
            printf("[task_rele] Rele %s\n", aplicado ? "LIGADO (bobina energizada)" : "DESLIGADO");
        }
        vTaskDelay(pdMS_TO_TICKS(PERIODO_RELE_MS));
    }
}
