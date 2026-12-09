/*
 * Cafeteira de capsula c/ FreeRTOS - placa GRUSEMB (Sist. Embarcados - Etapa 2)
 * ESP-IDF 5.5 + ESP32 DevKit 38 pinos
 * base: nosso projeto anterior (cafeteira-esp32-adaptada)
 *
 *   components/   -> drivers de cada periferico
 *   cafeteira.c   -> estado compartilhado (mutex), filas e semaforo
 *   estoque.c     -> agua/capsulas salvos na flash (NVS)
 *   tasks/        -> 1 task por periferico + maquina de estados
 *   ui/           -> telas e desenhos do OLED
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"

#include "tarefas.h"
#include "cafeteira.h"
#include "leds.h"
#include "botoes.h"
#include "buzzer.h"
#include "rele.h"
#include "potenciometro.h"
#include "dht11.h"
#include "oled.h"
#include "carga_pwm.h"
#include "uart_ext.h"

// tam. da pilha (no ESP-IDF é em bytes)
#define PILHA_PEQUENA  2560
#define PILHA_MEDIA    3072
#define PILHA_GRANDE   4096

static void configurar(const char *nome, esp_err_t resultado){
    printf("[app_main] Configurando %-14s: %s\n", nome,
           resultado == ESP_OK ? "OK" : esp_err_to_name(resultado));
}

static void configurar_perifericos(void){
    configurar("LEDs",          leds_configurar());
    configurar("botoes/chave",  botoes_configurar());
    configurar("buzzer",        buzzer_configurar());
    configurar("rele",          rele_configurar());
    configurar("potenciometro", potenciometro_configurar());
    configurar("DHT11",         dht11_configurar());
    configurar("I2C",           i2c_placa_configurar());
    configurar("PWM carga",     carga_pwm_configurar());
    configurar("UART J4",       uart_ext_configurar());
}

void app_main(void){
    printf("\n=============================================\n");
    printf(" CAFETEIRA RTOS - PLACA GRUSEMB\n");
    printf(" DIP: liga/desliga | POT: receita / vazao\n");
    printf(" BT2: cafe (1,5 s: duplo)\n");
    printf(" BT1: pagina / cancela (3 s: manutencao)\n");
    printf("=============================================\n");

    // 1) cria mutex, filas e semaforo ANTES das tasks
    cafeteira_criar_recursos();
    // 2) configura os perifericos
    configurar_perifericos();

    // 3) cria as tasks - prioridade: entradas 4 > controle 3 > atuadores 2 > interface 1
    xTaskCreate(task_botoes,        "botoes",   PILHA_MEDIA,   NULL, 4, NULL);
    xTaskCreate(task_maquina,       "maquina",  PILHA_GRANDE,  NULL, 3, NULL);
    xTaskCreate(task_potenciometro, "pot",      PILHA_PEQUENA, NULL, 3, NULL);
    xTaskCreate(task_dht11,         "dht11",    PILHA_MEDIA,   NULL, 3, NULL);
    xTaskCreate(task_aquecedor,     "aquecedor",PILHA_MEDIA,   NULL, 2, NULL);
    xTaskCreate(task_bomba,         "bomba",    PILHA_PEQUENA, NULL, 2, NULL);
    xTaskCreate(task_leds,          "leds",     PILHA_PEQUENA, NULL, 2, NULL);
    xTaskCreate(task_buzzer,        "buzzer",   PILHA_PEQUENA, NULL, 2, NULL);
    xTaskCreate(task_uart_ext,      "uart_j4",  PILHA_GRANDE,  NULL, 1, NULL);
    xTaskCreate(task_oled,          "oled",     PILHA_GRANDE,  NULL, 1, NULL);
}
