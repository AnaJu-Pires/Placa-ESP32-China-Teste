/*
 * task_carga_pwm - Saída de potência PWM (MOSFET Q1, borne J5)
 * Periódica: 50 ms.
 *   Chave DIP ON  -> duty = posição do potenciômetro (0 a 100 %)
 *   Chave DIP OFF -> duty = 0 % (carga desligada)
 */
#include <stdio.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "estado_placa.h"
#include "carga_pwm.h"

#define PERIODO_PWM_MS   50
#define ZONA_MORTA_PCT   2     // evita ficar alterando o duty por ruído do ADC

void task_carga_pwm(void *pvParameters){
    int duty_aplicado = 0;
    carga_pwm_definir_pct(0);

    while (1) {
        estado_bloquear();
        bool habilitado = estado()->chave_ligada;
        int  pot_pct    = estado()->pot_pct;
        estado_liberar();

        int duty = habilitado ? pot_pct : 0;
        if (duty >= 98) duty = 100;   // garante 100 % no fim do curso
        if (duty <= 2)  duty = 0;     // garante 0 % no início do curso

        if (abs(duty - duty_aplicado) >= ZONA_MORTA_PCT || (duty == 0 && duty_aplicado != 0)
            || (duty == 100 && duty_aplicado != 100)) {
            carga_pwm_definir_pct(duty);
            duty_aplicado = duty;
            estado_bloquear();
            estado()->pwm_pct = duty_aplicado;
            estado_liberar();
        }
        vTaskDelay(pdMS_TO_TICKS(PERIODO_PWM_MS));
    }
}
