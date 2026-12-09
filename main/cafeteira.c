/* cafeteira.c - estado compartilhado, filas e semáforos entre as tasks */
#include <string.h>
#include "cafeteira.h"
#include "config_cafeteira.h"
#include "esp_timer.h"

#define TAMANHO_FILA_EVENTOS  10
#define TAMANHO_FILA_SONS     6

QueueHandle_t     xFilaEventos  = NULL;
QueueHandle_t     xFilaSons     = NULL;
SemaphoreHandle_t xSemaforoTela = NULL;

static SemaphoreHandle_t xMutexEstado = NULL;
static cafeteira_t       s_cafeteira;

void cafeteira_criar_recursos(void){
    memset(&s_cafeteira, 0, sizeof(s_cafeteira));
    s_cafeteira.estado          = EST_DESLIGADA;
    s_cafeteira.cafe            = CAFE_ESPRESSO;
    s_cafeteira.temp_bloco_c    = TEMP_PADRAO_C;
    s_cafeteira.temp_inicial_c  = TEMP_PADRAO_C;
    s_cafeteira.temp_ambiente_c = (int)TEMP_PADRAO_C;

    xMutexEstado  = xSemaphoreCreateMutex();
    xFilaEventos  = xQueueCreate(TAMANHO_FILA_EVENTOS, sizeof(evento_t));
    xFilaSons     = xQueueCreate(TAMANHO_FILA_SONS, sizeof(som_t));
    xSemaforoTela = xSemaphoreCreateBinary();
    configASSERT(xMutexEstado && xFilaEventos && xFilaSons && xSemaforoTela);
}

void cafeteira_bloquear(void){ xSemaphoreTake(xMutexEstado, portMAX_DELAY); }
void cafeteira_liberar(void) { xSemaphoreGive(xMutexEstado); }
cafeteira_t *cafeteira(void) { return &s_cafeteira; }

void cafeteira_copiar(cafeteira_t *destino){
    cafeteira_bloquear();
    *destino = s_cafeteira;
    cafeteira_liberar();
}

void cafeteira_enviar_evento(tipo_evento_t tipo){
    evento_t evento = { .tipo = tipo };
    xQueueSend(xFilaEventos, &evento, 0);
}

void cafeteira_tocar(som_t som){
    xQueueSend(xFilaSons, &som, 0);   // fila cheia: o som é descartado, ninguém trava
}

void cafeteira_redesenhar(void){
    xSemaphoreGive(xSemaforoTela);
}

const char *cafe_nome(tipo_cafe_t cafe){
    static const char *nomes[] = { "RISTRETTO", "ESPRESSO", "LUNGO", "AGUA QUENTE" };
    return nomes[cafe];
}

int cafe_volume_ml(tipo_cafe_t cafe){
    static const int volumes[] = { RISTRETTO_ML, ESPRESSO_ML, LUNGO_ML, AGUA_QUENTE_ML };
    return volumes[cafe];
}

float cafe_vazao_ml_s(tipo_cafe_t cafe){
    static const int vazoes[] = { RISTRETTO_VAZAO_DECIMOS, ESPRESSO_VAZAO_DECIMOS,
                                  LUNGO_VAZAO_DECIMOS, AGUA_QUENTE_VAZAO_DECIMOS };
    return vazoes[cafe] / 10.0f;
}

int cafe_capsulas(tipo_cafe_t cafe){
    return cafe == CAFE_AGUA_QUENTE ? 0 : 1;
}

bool cafe_pressuriza(tipo_cafe_t cafe){
    return cafe != CAFE_AGUA_QUENTE;
}

const char *estado_nome(estado_maquina_t estado){
    static const char *nomes[] = { "DESLIGADA", "ECONOMIA", "AQUECENDO", "PRONTA", "PREPARANDO",
                                   "CAFE PRONTO", "ERRO", "MANUTENCAO" };
    return nomes[estado];
}

int64_t agora_ms(void){
    return esp_timer_get_time() / 1000;
}
