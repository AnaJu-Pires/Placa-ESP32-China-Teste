/*
 * task_uart_ext - UART2 no conector J4 (TX = pino 3, RX = pino 4)
 * Periódica: 1 s. Envia "PING n" e espera a mesma mensagem de volta.
 *   - Com um jumper ligando J4 pino 3 (TX) ao pino 4 (RX), o teste de loopback passa.
 *   - Com um conversor USB-serial no J4, o PC recebe os PINGs e o que for digitado
 *     no PC aparece no monitor do ESP-IDF como "recebido".
 */
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "estado_placa.h"
#include "uart_ext.h"

#define PERIODO_UART_MS      1000
#define TIMEOUT_RESPOSTA_MS  100

void task_uart_ext(void *pvParameters){
    char enviado[32];
    char recebido[64];
    uint32_t contador = 0;

    while (1) {
        int tam = snprintf(enviado, sizeof(enviado), "PING %lu\r\n", (unsigned long)contador++);

        uart_ext_limpar_entrada();
        uart_ext_enviar(enviado, tam);
        int lidos = uart_ext_receber(recebido, sizeof(recebido) - 1, TIMEOUT_RESPOSTA_MS);
        if (lidos < 0) {
            lidos = 0;
        }
        recebido[lidos] = '\0';

        bool voltou_igual = (lidos == tam) && (memcmp(enviado, recebido, tam) == 0);

        estado_bloquear();
        estado()->uart_enviados++;
        if (voltou_igual) {
            estado()->uart_recebidos_ok++;
        }
        estado()->uart_loopback_ok = voltou_igual;
        estado_liberar();

        if (lidos > 0 && !voltou_igual) {
            // Algo chegou, mas não é o eco: provavelmente um PC/outro dispositivo falando
            for (int i = 0; i < lidos; i++) {
                if (recebido[i] == '\r' || recebido[i] == '\n') recebido[i] = ' ';
            }
            printf("[task_uart_ext] Recebido no J4: \"%s\"\n", recebido);
        }
        vTaskDelay(pdMS_TO_TICKS(PERIODO_UART_MS));
    }
}
