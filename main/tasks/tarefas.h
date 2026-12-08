/* tarefas.h - protótipos de todas as tasks do teste (uma task por periférico) */
#pragma once

#include <stdint.h>

void task_potenciometro(void *pvParameters);
void task_botoes(void *pvParameters);
void task_leds(void *pvParameters);
void task_buzzer(void *pvParameters);
void task_dht11(void *pvParameters);
void task_rele(void *pvParameters);
void task_carga_pwm(void *pvParameters);
void task_uart_ext(void *pvParameters);
void task_oled(void *pvParameters);
void task_serial(void *pvParameters);

// Fila de pedidos de bipe atendida pela task_buzzer (criada em main.c antes das tasks)
void buzzer_fila_criar(void);
void buzzer_pedir_bipe(uint8_t quantidade, uint16_t duracao_ms);
