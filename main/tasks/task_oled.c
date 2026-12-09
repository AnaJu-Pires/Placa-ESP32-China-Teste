/*
 * task_oled - display SSD1306 128x64 no I2C (SDA 21 / SCL 22, endereço 0x3C)
 *
 * ~10 quadros por segundo: espera o semáforo xSemaforoTela por até 100 ms.
 * Se a task_maquina sinalizar (botão, troca de estado), redesenha na hora;
 * senão redesenha por tempo, para as animações continuarem.
 * Copia o estado com o mutex e desenha com a cópia (o mutex fica preso só
 * alguns microssegundos, e não os ~25 ms da transferência I2C).
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "oled.h"
#include "telas.h"

#define QUADRO_MS          100
#define QUADROS_ABERTURA   25

static bool iniciar_display(void){
    uint8_t enderecos[8];
    int qtd = i2c_placa_escanear(enderecos, 8);
    printf("[task_oled] I2C: %d dispositivo(s):", qtd);
    for (int i = 0; i < qtd; i++) printf(" 0x%02X", enderecos[i]);
    printf("\n");

    if (oled_configurar(0x3C) == ESP_OK) return true;
    if (oled_configurar(0x3D) == ESP_OK) return true;
    return false;
}

void task_oled(void *pvParameters){
    while (!iniciar_display()) {
        printf("[task_oled] OLED nao respondeu. Tentando de novo em 5 s.\n");
        vTaskDelay(pdMS_TO_TICKS(5000));
    }

    // Animação de abertura: xícara enchendo
    for (uint32_t q = 0; q < QUADROS_ABERTURA; q++) {
        oled_limpar();
        tela_abertura(q);
        oled_atualizar();
        vTaskDelay(pdMS_TO_TICKS(QUADRO_MS));
    }

    uint32_t quadro = 0;
    cafeteira_t copia;
    while (1) {
        xSemaphoreTake(xSemaforoTela, pdMS_TO_TICKS(QUADRO_MS));
        cafeteira_copiar(&copia);
        telas_desenhar(&copia, quadro++);
        if (oled_atualizar() != ESP_OK) {
            printf("[task_oled] Falha no I2C ao atualizar o display\n");
            vTaskDelay(pdMS_TO_TICKS(500));
        }
    }
}
