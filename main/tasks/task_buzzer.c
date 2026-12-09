/*
 * task_buzzer - buzzer ATIVO BZ1 (GPIO13 -> Q2)
 * Aperiódica: fica bloqueada na xFilaSons até alguma task pedir um som.
 * Como o buzzer é ativo (tom fixo), cada "melodia" é um ritmo de bipes.
 * Obs.: o buzzer é 5 V e só toca com a fonte de bancada ligada (não pelo USB).
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "buzzer.h"

typedef struct { uint16_t ligado_ms, desligado_ms; } bipe_t;

#define RITMO(...) { .bipes = (const bipe_t[]){ __VA_ARGS__ }, \
                     .qtd = sizeof((const bipe_t[]){ __VA_ARGS__ }) / sizeof(bipe_t) }

typedef struct { const bipe_t *bipes; int qtd; } ritmo_t;

static const ritmo_t ritmos[] = {
    [SOM_CLIQUE]      = RITMO({25, 0}),
    [SOM_LIGAR]       = RITMO({60, 60}, {60, 60}, {150, 0}),
    [SOM_DESLIGAR]    = RITMO({150, 60}, {60, 0}),
    [SOM_PRONTA]      = RITMO({80, 80}, {250, 0}),
    [SOM_CAFE_PRONTO] = RITMO({70, 70}, {70, 70}, {70, 200}, {400, 0}),
    [SOM_ERRO]        = RITMO({200, 120}, {200, 120}, {200, 0}),
    [SOM_CANCELAR]    = RITMO({350, 0}),
    [SOM_CONFIRMAR]   = RITMO({50, 50}, {50, 0}),
};

void task_buzzer(void *pvParameters){
    som_t som;
    while (1) {
        if (xQueueReceive(xFilaSons, &som, portMAX_DELAY) == pdTRUE) {
            const ritmo_t *r = &ritmos[som];
            for (int i = 0; i < r->qtd; i++) {
                buzzer_definir(true);
                vTaskDelay(pdMS_TO_TICKS(r->bipes[i].ligado_ms));
                buzzer_definir(false);
                if (r->bipes[i].desligado_ms) {
                    vTaskDelay(pdMS_TO_TICKS(r->bipes[i].desligado_ms));
                }
            }
            vTaskDelay(pdMS_TO_TICKS(40));   // separa um som do próximo
        }
    }
}
