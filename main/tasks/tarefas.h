/* tarefas.h - protótipos das tasks da cafeteira (uma task por periférico + a máquina) */
#pragma once

void task_botoes(void *pvParameters);         // BT1, BT2 e chave DIP -> xFilaEventos
void task_potenciometro(void *pvParameters);  // ADC do RV1 -> estado
void task_dht11(void *pvParameters);          // temperatura/umidade ambiente -> estado
void task_maquina(void *pvParameters);        // máquina de estados da cafeteira
void task_aquecedor(void *pvParameters);      // modelo térmico + termostato no relé K1
void task_bomba(void *pvParameters);          // PWM da "bomba" no J5 (vazão em mL/s)
void task_leds(void *pvParameters);           // LEDs de status
void task_buzzer(void *pvParameters);         // toca os sons da xFilaSons
void task_oled(void *pvParameters);           // telas, desenhos e animações
void task_uart_ext(void *pvParameters);       // telemetria e comandos pelo J4
