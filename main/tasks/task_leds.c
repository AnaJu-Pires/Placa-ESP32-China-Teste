/*
 * task_leds - LED vermelho, verde e azul (GPIO 26/27/14)
 * periodica 50ms, prioridade 2. só le o estado e escolhe o padrao
 *
 *   vermelho = calor/erro | verde = pronta | azul = agua
 *   desligada   -> tudo apagado
 *   economia    -> verde pisca a cada 3s
 *   aquecendo   -> vermelho pisca devagar (azul fixo se tem cafe na fila)
 *   pronta      -> verde fixo (vermelho = rele ligado)
 *   preparando  -> azul pisca conforme a vazao
 *   cafe pronto -> as 3 cores girando
 *   manutencao  -> azul pisca (agua) ou verde pisca (capsula)
 *   erro        -> vermelho fixo (pisca rapido se for erro na flash)
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "config_cafeteira.h"
#include "leds.h"

#define PERIODO_LEDS_MS  50

void task_leds(void *pvParameters){
    // teste rapido dos LEDs no boot
    const int ordem[3] = { LED_VERMELHO, LED_VERDE, LED_AZUL };
    for (int i = 0; i < 3; i++) {
        leds_apagar_todos();
        leds_definir(ordem[i], true);
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    leds_apagar_todos();

    int64_t fase_azul_ms = 0;   // p/ piscar o azul no ritmo da vazao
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
            // 1 mL/s = 1 piscada/s, 3 mL/s = 3...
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
