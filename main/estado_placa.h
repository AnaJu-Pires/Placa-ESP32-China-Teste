/*
 * estado_placa.h
 *
 * Estado compartilhado entre as tasks. Cada task escreve só os campos do seu periférico
 * e lê os demais. O acesso é protegido por um mutex (estado_bloquear / estado_liberar).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    MODO_LEDS_BARRA = 0,      // LEDs mostram o nível do potenciômetro (barra de 3 LEDs)
    MODO_LEDS_SEQUENCIAL,     // LEDs acendem em sequência LED1 -> LED2 -> LED3
} modo_leds_t;

typedef struct {
    // Potenciômetro (task_potenciometro)
    int pot_bruto;            // 0 a 4095
    int pot_mv;               // tensão no cursor em mV
    int pot_pct;              // 0 a 100 %

    // DHT11 (task_dht11)
    bool     dht_valido;
    int      dht_temperatura;  // °C
    int      dht_umidade;      // %
    uint32_t dht_leituras_ok;
    uint32_t dht_falhas;

    // Botões e chave (task_botoes)
    bool     bt1_pressionado;
    bool     bt2_pressionado;
    uint32_t bt1_contagem;
    uint32_t bt2_contagem;
    bool     chave_ligada;

    // Saídas
    bool        rele_ligado;   // pedido pelo BT1, aplicado pela task_rele
    int         pwm_pct;       // duty aplicado na carga (task_carga_pwm)
    modo_leds_t modo_leds;     // trocado pelo BT2

    // UART externa (task_uart_ext)
    uint32_t uart_enviados;
    uint32_t uart_recebidos_ok;
    bool     uart_loopback_ok; // última mensagem voltou igual?

    // I2C / OLED (task_oled)
    bool    oled_ok;
    int     i2c_qtd_dispositivos;
    uint8_t i2c_enderecos[8];
} estado_placa_t;

void estado_iniciar(void);
void estado_bloquear(void);
void estado_liberar(void);

// Ponteiro para o estado. Só use entre estado_bloquear() e estado_liberar().
estado_placa_t *estado(void);

// Copia o estado inteiro de uma vez (já faz bloquear/liberar).
void estado_copiar(estado_placa_t *destino);
