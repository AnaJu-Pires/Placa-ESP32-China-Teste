/* estado_placa.c - estado compartilhado protegido por mutex */
#include <string.h>
#include "estado_placa.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static estado_placa_t    s_estado;
static SemaphoreHandle_t s_mutex_estado = NULL;

void estado_iniciar(void){
    memset(&s_estado, 0, sizeof(s_estado));
    s_estado.modo_leds = MODO_LEDS_BARRA;
    s_mutex_estado = xSemaphoreCreateMutex();
}

void estado_bloquear(void){
    xSemaphoreTake(s_mutex_estado, portMAX_DELAY);
}

void estado_liberar(void){
    xSemaphoreGive(s_mutex_estado);
}

estado_placa_t *estado(void){
    return &s_estado;
}

void estado_copiar(estado_placa_t *destino){
    estado_bloquear();
    *destino = s_estado;
    estado_liberar();
}
