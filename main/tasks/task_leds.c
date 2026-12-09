/*
 * task_leds - LEDs coloridos: vermelho, verde e azul (LED1/2/3 = GPIO 26/27/14)
 * Periódica: 50 ms. Só lê o estado e escolhe o padrão. O índice de cada cor
 * fica em config_cafeteira.h (LED_VERMELHO, LED_VERDE, LED_AZUL).
 *
 * Significado das cores:
 *   VERMELHO = calor / alerta   (resistência ligada ou erro)
 *   VERDE    = pronta / ok
 *   AZUL     = água em movimento (café saindo, fila, reposição de água)
 *
 *   Desligada    tudo apagado
 *   Economia     verde dá uma piscadinha a cada 3 s
 *   Aquecendo    vermelho pisca devagar; azul fixo se tem café na fila
 *   Pronta       verde fixo; vermelho acende junto quando o termostato liga o relé
 *   Preparando   azul pisca mais rápido quanto maior a vazão (mL/s); vermelho = relé
 *   Café pronto  vermelho -> verde -> azul girando (comemoração)
 *   Manutenção   azul pisca (água) ou verde pisca (cápsulas)
 *   Erro         vermelho fixo (pisca rápido se a falha é na flash)
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "config_cafeteira.h"
#include "leds.h"

#define PERIODO_LEDS_MS  50

void task_leds(void *pvParameters){
    // Autoteste rápido: vermelho, verde, azul
    const int ordem[3] = { LED_VERMELHO, LED_VERDE, LED_AZUL };
    for (int i = 0; i < 3; i++) {
        leds_apagar_todos();
        leds_definir(ordem[i], true);
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    leds_apagar_todos();

    int64_t fase_azul_ms = 0;   // acumula "tempo de vazão" para piscar o azul no ritmo da água
    TickType_t xUltimoAcordar = xTaskGetTickCount();
    while (1) {
        cafeteira_t c;
        cafeteira_copiar(&c);
        int64_t t = agora_ms();
        bool rapido = (t / 150) % 2;
        bool medio  = (t / 300) % 2;
        bool lento  = (t / 800) % 2;
        bool vermelho = false, verde = false, azul = false;

        switch (c.estado) {
        case EST_DESLIGADA:
            break;
        case EST_ECO:
            verde = (t % 3000) < 80;
            break;
        case EST_AQUECENDO:
            vermelho = lento;
            azul     = c.cafe_na_fila;
            break;
        case EST_PRONTA:
            verde    = true;
            vermelho = c.rele_ligado;
            break;
        case EST_PREPARANDO:
            // 1 mL/s pisca 1 vez por segundo, 3 mL/s pisca 3 vezes, ...
            fase_azul_ms += (int64_t)(c.vazao_ml_s * PERIODO_LEDS_MS);
            azul     = c.fase == FASE_PRESSURIZANDO ? rapido : (fase_azul_ms % 1000) < 500;
            vermelho = c.rele_ligado;
            break;
        case EST_CAFE_PRONTO: {
            int vez = (int)((t / 200) % 3);
            vermelho = vez == 0;
            verde    = vez == 1;
            azul     = vez == 2;
            break;
        }
        case EST_MANUTENCAO:
            azul  = c.item_repor == REPOR_AGUA && medio;
            verde = c.item_repor == REPOR_CAPSULAS && medio;
            break;
        case EST_ERRO:
            vermelho = (c.motivos_erro & FALHA_NVS) ? rapido : true;
            break;
        }
        leds_definir(LED_VERMELHO, vermelho);
        leds_definir(LED_VERDE, verde);
        leds_definir(LED_AZUL, azul);
        vTaskDelayUntil(&xUltimoAcordar, pdMS_TO_TICKS(PERIODO_LEDS_MS));
    }
}
