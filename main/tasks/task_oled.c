/*
 * task_oled - Barramento I2C + display OLED SSD1306 (U3)
 * Ao iniciar faz a varredura do I2C (mostra no terminal todos os endereços que responderam;
 * dispositivos ligados em J2/J3 também aparecem). Depois desenha o painel a cada 250 ms.
 * Se o display não responder, tenta de novo a cada 3 s.
 */
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "tarefas.h"
#include "estado_placa.h"
#include "oled.h"

#define PERIODO_OLED_MS        250
#define NOVA_TENTATIVA_MS      3000
#define TROCA_PAGINA_MS        2000   // só usado no display de 128x32
#define TAM_LINHA              40     // folga; o que passar de 21 colunas é cortado no display

static void escanear_i2c(void){
    uint8_t enderecos[8];
    int qtd = i2c_placa_escanear(enderecos, 8);

    printf("[task_oled] Varredura I2C: %d dispositivo(s)", qtd);
    for (int i = 0; i < qtd; i++) {
        printf(" 0x%02X", enderecos[i]);
    }
    printf("\n");

    estado_bloquear();
    estado()->i2c_qtd_dispositivos = qtd;
    memcpy(estado()->i2c_enderecos, enderecos, sizeof(enderecos));
    estado_liberar();
}

static bool procurar_e_iniciar_oled(void){
    escanear_i2c();
    estado_placa_t e;
    estado_copiar(&e);
    for (int i = 0; i < e.i2c_qtd_dispositivos; i++) {
        uint8_t end = e.i2c_enderecos[i];
        if ((end == 0x3C || end == 0x3D) && oled_configurar(end) == ESP_OK) {
            printf("[task_oled] OLED iniciado no endereco 0x%02X\n", end);
            return true;
        }
    }
    printf("[task_oled] OLED NAO encontrado (esperado em 0x3C ou 0x3D)\n");
    return false;
}

// Monta as 8 linhas de texto do painel
static void montar_linhas(const estado_placa_t *e, char linhas[8][TAM_LINHA]){
    const int n = TAM_LINHA;
    unsigned long segundos = (unsigned long)(esp_timer_get_time() / 1000000);

    snprintf(linhas[0], n, "TESTE PLACA t=%lus", segundos);
    snprintf(linhas[1], n, "POT %4d %4dmV %3d%%", e->pot_bruto, e->pot_mv, e->pot_pct);
    if (e->dht_valido) {
        snprintf(linhas[2], n, "DHT %2dC %2d%% e:%lu", e->dht_temperatura, e->dht_umidade,
                 (unsigned long)e->dht_falhas);
    } else {
        snprintf(linhas[2], n, "DHT ERRO ok:%lu e:%lu", (unsigned long)e->dht_leituras_ok,
                 (unsigned long)e->dht_falhas);
    }
    // '*' aparece enquanto o botão está apertado; o número conta os pressionamentos
    snprintf(linhas[3], n, "BT1 %c%-3lu BT2 %c%-3lu",
             e->bt1_pressionado ? '*' : ' ', (unsigned long)(e->bt1_contagem % 1000),
             e->bt2_pressionado ? '*' : ' ', (unsigned long)(e->bt2_contagem % 1000));
    snprintf(linhas[4], n, "RELE:%s PWM:%3d%%", e->rele_ligado ? "LIG" : "DES", e->pwm_pct);
    snprintf(linhas[5], n, "LED:%s DIP:%s", e->modo_leds == MODO_LEDS_BARRA ? "BARRA" : "SEQUENC",
             e->chave_ligada ? "ON" : "OFF");
    snprintf(linhas[6], n, "UART:%lu/%lu %s", (unsigned long)e->uart_recebidos_ok,
             (unsigned long)e->uart_enviados, e->uart_loopback_ok ? "OK" : "SEM ECO");

    int pos = snprintf(linhas[7], n, "I2C:");
    for (int i = 0; i < e->i2c_qtd_dispositivos && pos < n - 3; i++) {
        pos += snprintf(&linhas[7][pos], n - pos, "%02X ", e->i2c_enderecos[i]);
    }
}

void task_oled(void *pvParameters){
    char linhas[8][TAM_LINHA];
    estado_placa_t e;
    int pagina = 0;
    int tempo_pagina_ms = 0;

    bool oled_ok = procurar_e_iniciar_oled();
    while (!oled_ok) {
        vTaskDelay(pdMS_TO_TICKS(NOVA_TENTATIVA_MS));
        oled_ok = procurar_e_iniciar_oled();
    }
    estado_bloquear();
    estado()->oled_ok = true;
    estado_liberar();

    while (1) {
        estado_copiar(&e);
        montar_linhas(&e, linhas);

        oled_limpar();
        if (OLED_LINHAS_TEXTO >= 8) {
            for (int i = 0; i < 8; i++) {
                oled_escrever(i, 0, linhas[i]);
            }
        } else {
            // Display de 128x32: 4 linhas por vez, alternando a página
            for (int i = 0; i < OLED_LINHAS_TEXTO; i++) {
                oled_escrever(i, 0, linhas[pagina * OLED_LINHAS_TEXTO + i]);
            }
            tempo_pagina_ms += PERIODO_OLED_MS;
            if (tempo_pagina_ms >= TROCA_PAGINA_MS) {
                tempo_pagina_ms = 0;
                pagina = (pagina + 1) % (8 / OLED_LINHAS_TEXTO);
            }
        }

        if (oled_atualizar() != ESP_OK) {
            printf("[task_oled] Falha ao enviar dados ao OLED\n");
        }
        vTaskDelay(pdMS_TO_TICKS(PERIODO_OLED_MS));
    }
}
