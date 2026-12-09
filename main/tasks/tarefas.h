// tarefas.h - prototipos das tasks
#pragma once

void task_botoes(void *pvParameters);         // BT1, BT2 e chave DIP -> xFilaEventos
void task_potenciometro(void *pvParameters);  // ADC do RV1 -> estado
void task_dht11(void *pvParameters);          // temp/umidade -> estado
void task_maquina(void *pvParameters);        // maquina de estados
void task_aquecedor(void *pvParameters);      // modelo termico + rele
void task_bomba(void *pvParameters);          // PWM da bomba (J5)
void task_leds(void *pvParameters);           // LEDs de status
void task_buzzer(void *pvParameters);         // toca os sons da xFilaSons
void task_oled(void *pvParameters);           // telas
void task_uart_ext(void *pvParameters);       // telemetria e comandos pelo J4
