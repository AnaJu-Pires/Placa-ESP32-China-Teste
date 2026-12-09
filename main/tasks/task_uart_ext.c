/*
 * task_uart_ext - UART2 no conector J4 (TX = GPIO17 / pino 3, RX = GPIO16 / pino 4)
 *
 * 1) Telemetria: a cada 1 s envia uma linha CSV com o estado da cafeteira
 *    (dá para abrir num conversor USB-serial e plotar no PC, 115200 8N1).
 * 2) Comandos: recebe linhas de texto e transforma em eventos para a task_maquina:
 *      LIGA (acorda do modo economia) | DESLIGA (modo economia) | CAFE | DUPLO | CANCELA | STATUS
 *    O desligamento de verdade é só pela chave DIP (segurança: ninguém liga a resistência
 *    pela serial com a chave geral em OFF).
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "uart_ext.h"

#define PERIODO_TELEMETRIA_MS  1000
#define ESPERA_LEITURA_MS      100

static void enviar(const char *texto){
    uart_ext_enviar(texto, strlen(texto));
}

static void enviar_status(bool cabecalho){
    cafeteira_t c;
    cafeteira_copiar(&c);
    char linha[160];
    if (cabecalho) {
        enviar("t_ms;estado;cafe;duplo;bloco_C;amb_C;umid;rele;vol_mL;alvo_mL;vazao_mL_s;pwm;agua_mL;caps\r\n");
    }
    snprintf(linha, sizeof(linha), "%lld;%s;%s;%d;%.1f;%d;%d;%d;%.1f;%d;%.2f;%d;%d;%d\r\n",
             (long long)agora_ms(), estado_nome(c.estado), cafe_nome(c.cafe), c.duplo, c.temp_bloco_c,
             c.temp_ambiente_c, c.umidade_pct, c.rele_ligado, c.volume_ml, c.volume_alvo_ml,
             c.vazao_ml_s, c.bomba_duty, c.agua_ml, c.capsulas);
    enviar(linha);
    cafeteira_bloquear();
    cafeteira()->uart_linhas_enviadas++;
    cafeteira_liberar();
}

static void tratar_comando(char *cmd){
    for (char *p = cmd; *p; p++) *p = (char)toupper((unsigned char)*p);
    tipo_evento_t evt;
    if      (strcmp(cmd, "LIGA") == 0)    evt = EVT_CMD_ACORDAR;
    else if (strcmp(cmd, "DESLIGA") == 0) evt = EVT_CMD_DORMIR;
    else if (strcmp(cmd, "CAFE") == 0)    evt = EVT_CMD_PREPARAR;
    else if (strcmp(cmd, "DUPLO") == 0)   evt = EVT_BT2_LONGO;
    else if (strcmp(cmd, "CANCELA") == 0) evt = EVT_CMD_CANCELAR;
    else if (strcmp(cmd, "STATUS") == 0)  { enviar_status(true); return; }
    else {
        enviar("? comandos: LIGA DESLIGA CAFE DUPLO CANCELA STATUS\r\n");
        return;
    }
    cafeteira_enviar_evento(evt);
    cafeteira_bloquear();
    cafeteira()->uart_comandos++;
    cafeteira_liberar();
    printf("[task_uart_ext] Comando recebido no J4: %s\n", cmd);
    enviar("OK\r\n");
}

void task_uart_ext(void *pvParameters){
    char linha[32];
    int  tam = 0;
    int64_t proxima_telemetria = agora_ms();
    enviar("\r\nCafeteira RTOS - comandos: LIGA DESLIGA CAFE DUPLO CANCELA STATUS\r\n");
    enviar_status(true);

    while (1) {
        char buf[16];
        int lidos = uart_ext_receber(buf, sizeof(buf), ESPERA_LEITURA_MS);
        for (int i = 0; i < lidos; i++) {
            char ch = buf[i];
            if (ch == '\r' || ch == '\n') {
                if (tam > 0) {
                    linha[tam] = '\0';
                    tratar_comando(linha);
                    tam = 0;
                }
            } else if (tam < (int)sizeof(linha) - 1) {
                linha[tam++] = ch;
            }
        }
        if (agora_ms() >= proxima_telemetria) {
            proxima_telemetria += PERIODO_TELEMETRIA_MS;
            enviar_status(false);
        }
    }
}
