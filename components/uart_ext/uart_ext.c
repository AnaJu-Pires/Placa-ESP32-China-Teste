/* uart_ext.c - UART2 no conector J4 */
#include "uart_ext.h"
#include "placa_pinos.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"

#define UART_EXT_PORTA     UART_NUM_2
#define UART_EXT_BUF_RX    512

esp_err_t uart_ext_configurar(void){
    uart_config_t uart_conf = {
        .baud_rate  = UART_EXT_BAUDRATE,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    esp_err_t err = uart_driver_install(UART_EXT_PORTA, UART_EXT_BUF_RX, 0, 0, NULL, 0);
    if (err != ESP_OK) {
        return err;
    }
    err = uart_param_config(UART_EXT_PORTA, &uart_conf);
    if (err != ESP_OK) {
        return err;
    }
    return uart_set_pin(UART_EXT_PORTA, PINO_UART_TX, PINO_UART_RX,
                        UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
}

int uart_ext_enviar(const char *dados, size_t tamanho){
    return uart_write_bytes(UART_EXT_PORTA, dados, tamanho);
}

int uart_ext_receber(char *buffer, size_t tamanho_max, int timeout_ms){
    return uart_read_bytes(UART_EXT_PORTA, buffer, tamanho_max, pdMS_TO_TICKS(timeout_ms));
}

void uart_ext_limpar_entrada(void){
    uart_flush_input(UART_EXT_PORTA);
}
