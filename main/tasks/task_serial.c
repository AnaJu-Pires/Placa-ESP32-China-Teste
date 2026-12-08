/*
 * task_serial - Painel no terminal (idf.py monitor)
 * Periódica: 1 s, prioridade mais baixa. Mostra o estado de todos os periféricos.
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tarefas.h"
#include "estado_placa.h"

#define PERIODO_SERIAL_MS  1000

void task_serial(void *pvParameters){
    estado_placa_t e;

    while (1) {
        estado_copiar(&e);

        printf("\n[task_serial] ---------------- ESTADO DA PLACA ----------------\n");
        printf("  POT   : bruto=%4d  tensao=%4d mV  posicao=%3d%%\n",
               e.pot_bruto, e.pot_mv, e.pot_pct);
        if (e.dht_valido) {
            printf("  DHT11 : %d C  %d %%UR  (leituras ok=%lu, falhas=%lu)\n",
                   e.dht_temperatura, e.dht_umidade,
                   (unsigned long)e.dht_leituras_ok, (unsigned long)e.dht_falhas);
        } else {
            printf("  DHT11 : SEM LEITURA VALIDA (ok=%lu, falhas=%lu)\n",
                   (unsigned long)e.dht_leituras_ok, (unsigned long)e.dht_falhas);
        }
        printf("  BT1   : %s (contagem=%lu)   BT2: %s (contagem=%lu)   CHAVE DIP: %s\n",
               e.bt1_pressionado ? "APERTADO" : "solto", (unsigned long)e.bt1_contagem,
               e.bt2_pressionado ? "APERTADO" : "solto", (unsigned long)e.bt2_contagem,
               e.chave_ligada ? "ON" : "OFF");
        printf("  RELE  : %s   PWM carga J5: %d%%   LEDs: %s\n",
               e.rele_ligado ? "LIGADO" : "DESLIGADO", e.pwm_pct,
               e.modo_leds == MODO_LEDS_BARRA ? "BARRA (pot)" : "SEQUENCIAL");
        printf("  UART J4: eco %lu/%lu  (%s)\n",
               (unsigned long)e.uart_recebidos_ok, (unsigned long)e.uart_enviados,
               e.uart_loopback_ok ? "LOOPBACK OK" : "sem eco");
        printf("  I2C   : %d dispositivo(s)   OLED: %s\n",
               e.i2c_qtd_dispositivos, e.oled_ok ? "OK" : "NAO ENCONTRADO");

        vTaskDelay(pdMS_TO_TICKS(PERIODO_SERIAL_MS));
    }
}
