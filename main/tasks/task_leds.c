/*
 * task_leds - LED1 (GPIO26), LED2 (GPIO27), LED3 (GPIO14)
 * Periódica: 50 ms. Só lê o estado e escolhe o padrão:
 *
 *   Desligada   LED1 dá uma piscadinha a cada 3 s (standby)
 *   Aquecendo   LED1 pisca devagar; LED2 fixo se tem café na fila
 *   Pronta      LED1 fixo
 *   Preparando  barra de progresso: LED1 -> LED2 -> LED3, o próximo piscando
 *   Café pronto os 3 piscam juntos (comemoração)
 *   Manutenção  LED1 pisca (água) ou LED2 pisca (cápsulas)
 *   Erro        LED3 fixo (pisca rápido se a falha é na flash)
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "leds.h"

#define PERIODO_LEDS_MS  50

void task_leds(void *pvParameters){
    // Autoteste rápido: acende um por um
    for (int i = 0; i < 3; i++) {
        leds_mascara(1 << i);
        vTaskDelay(pdMS_TO_TICKS(150));
    }
    leds_apagar_todos();

    TickType_t xUltimoAcordar = xTaskGetTickCount();
    while (1) {
        cafeteira_t c;
        cafeteira_copiar(&c);
        int64_t t = agora_ms();
        bool rapido = (t / 150) % 2;
        bool medio  = (t / 300) % 2;
        bool lento  = (t / 800) % 2;
        uint8_t m = 0;

        switch (c.estado) {
        case EST_DESLIGADA:
            m = (t % 3000 < 80) ? 0x01 : 0;
            break;
        case EST_AQUECENDO:
            m = (lento ? 0x01 : 0) | (c.cafe_na_fila ? 0x02 : 0);
            break;
        case EST_PRONTA:
            m = 0x01;
            break;
        case EST_PREPARANDO: {
            int pct  = c.volume_alvo_ml ? (int)(c.volume_ml * 100) / c.volume_alvo_ml : 0;
            int cheios = pct * 3 / 100;            // 0..3 LEDs completos
            m = (uint8_t)((1 << cheios) - 1);
            if (cheios < 3 && medio) m |= (uint8_t)(1 << cheios);
            break;
        }
        case EST_CAFE_PRONTO:
            m = medio ? 0x07 : 0;
            break;
        case EST_MANUTENCAO:
            m = (c.item_repor == REPOR_AGUA) ? (medio ? 0x01 : 0) : (medio ? 0x02 : 0);
            break;
        case EST_ERRO:
            m = (c.motivos_erro & FALHA_NVS) ? (rapido ? 0x04 : 0) : 0x04;
            break;
        }
        leds_mascara(m);
        vTaskDelayUntil(&xUltimoAcordar, pdMS_TO_TICKS(PERIODO_LEDS_MS));
    }
}
