/*
 * task_bomba - PWM da carga no J5 (GPIO32 -> PC817 U1 -> MOSFET Q1)
 * Periódica: 50 ms. Representa a bomba d'água: o duty é proporcional à vazão em mL/s
 * pedida pela task_maquina (100 % = 4,0 mL/s). Aplica uma rampa (soft start) de
 * 5 % a cada 50 ms para não dar tranco na carga.
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "carga_pwm.h"

#define PERIODO_BOMBA_MS  50
#define RAMPA_PCT         5

void task_bomba(void *pvParameters){
    int duty = 0;
    TickType_t xUltimoAcordar = xTaskGetTickCount();
    while (1) {
        cafeteira_bloquear();
        int alvo = cafeteira()->bomba_duty_alvo;
        cafeteira_liberar();

        if (duty < alvo)      duty = (duty + RAMPA_PCT > alvo) ? alvo : duty + RAMPA_PCT;
        else if (duty > alvo) duty = (duty - RAMPA_PCT < alvo) ? alvo : duty - RAMPA_PCT;
        carga_pwm_definir_pct(duty);

        cafeteira_bloquear();
        cafeteira()->bomba_duty = duty;
        cafeteira_liberar();
        vTaskDelayUntil(&xUltimoAcordar, pdMS_TO_TICKS(PERIODO_BOMBA_MS));
    }
}
