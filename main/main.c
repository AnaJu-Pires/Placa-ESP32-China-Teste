/*
 * Firmware de teste dos periféricos da placa (projeto PCB do Gabriel - GRUSEMB)
 *
 * ESP-IDF v5.5.x + FreeRTOS | ESP32 DevKit 38 pinos
 *
 * Organização:
 *   components/<periferico>/  -> drivers (configuração por struct e funções de acesso)
 *   main/tasks/task_<...>.c   -> uma task FreeRTOS por periférico
 *   main/estado_placa.c       -> estado compartilhado entre as tasks (protegido por mutex)
 *
 * O plano de teste (o que cada task valida e como observar) está no README.md.
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"

#include "tarefas.h"
#include "estado_placa.h"
#include "leds.h"
#include "botoes.h"
#include "buzzer.h"
#include "rele.h"
#include "potenciometro.h"
#include "dht11.h"
#include "oled.h"
#include "carga_pwm.h"
#include "uart_ext.h"

#define PILHA_TASK  3072   // em BYTES no ESP-IDF

// Configura um periférico e mostra no terminal se deu certo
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
    printf(" TESTE DOS PERIFERICOS - PLACA GRUSEMB\n");
    printf("=============================================\n");

    estado_iniciar();
    buzzer_fila_criar();
    configurar_perifericos();

    // Criação das tasks: uma por periférico
    // Prioridade 3: aquisição e entradas | 2: atuadores | 1: comunicação e exibição
    xTaskCreate(task_potenciometro, "task_potenciometro", PILHA_TASK, NULL, 3, NULL);
    xTaskCreate(task_botoes,        "task_botoes",        PILHA_TASK, NULL, 3, NULL);
    xTaskCreate(task_dht11,         "task_dht11",         PILHA_TASK, NULL, 3, NULL);
    xTaskCreate(task_leds,          "task_leds",          PILHA_TASK, NULL, 2, NULL);
    xTaskCreate(task_buzzer,        "task_buzzer",        PILHA_TASK, NULL, 2, NULL);
    xTaskCreate(task_rele,          "task_rele",          PILHA_TASK, NULL, 2, NULL);
    xTaskCreate(task_carga_pwm,     "task_carga_pwm",     PILHA_TASK, NULL, 2, NULL);
    xTaskCreate(task_uart_ext,      "task_uart_ext",      PILHA_TASK, NULL, 1, NULL);
    xTaskCreate(task_oled,          "task_oled",          4096,       NULL, 1, NULL);
    xTaskCreate(task_serial,        "task_serial",        PILHA_TASK, NULL, 1, NULL);
}
