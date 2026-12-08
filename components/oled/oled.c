/* oled.c - driver mínimo do SSD1306 por I2C (driver i2c_master do ESP-IDF v5.x) */
#include <string.h>
#include "oled.h"
#include "placa_pinos.h"
#include "driver/i2c_master.h"

#define I2C_TIMEOUT_MS   50

extern const uint8_t fonte5x7[][5];   // fonte5x7.c (ASCII 0x20 a 0x7E)

static i2c_master_bus_handle_t s_barramento = NULL;
static i2c_master_dev_handle_t s_oled       = NULL;
static uint8_t s_buffer[OLED_LARGURA * OLED_ALTURA / 8];

esp_err_t i2c_placa_configurar(void){
    i2c_master_bus_config_t bus_conf = {
        .i2c_port            = I2C_NUM_0,
        .sda_io_num          = PINO_I2C_SDA,
        .scl_io_num          = PINO_I2C_SCL,
        .clk_source          = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt   = 7,
        .flags.enable_internal_pullup = true,   // a placa já tem R2/R13 de 4k7
    };
    return i2c_new_master_bus(&bus_conf, &s_barramento);
}

int i2c_placa_escanear(uint8_t *enderecos, int maximo){
    int qtd = 0;
    for (uint8_t end = 0x08; end < 0x78 && qtd < maximo; end++) {
        if (i2c_master_probe(s_barramento, end, I2C_TIMEOUT_MS) == ESP_OK) {
            enderecos[qtd++] = end;
        }
    }
    return qtd;
}

static esp_err_t oled_comandos(const uint8_t *cmds, size_t qtd){
    uint8_t buf[32];
    buf[0] = 0x00;   // byte de controle: comandos
    memcpy(&buf[1], cmds, qtd);
    return i2c_master_transmit(s_oled, buf, qtd + 1, I2C_TIMEOUT_MS);
}

esp_err_t oled_configurar(uint8_t endereco){
    i2c_device_config_t dev_conf = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = endereco,
        .scl_speed_hz    = OLED_I2C_FREQ_HZ,
    };
    esp_err_t err = i2c_master_bus_add_device(s_barramento, &dev_conf, &s_oled);
    if (err != ESP_OK) {
        return err;
    }

    const uint8_t init[] = {
        0xAE,                               // display desligado
        0xD5, 0x80,                         // clock
        0xA8, OLED_ALTURA - 1,              // multiplex (63 ou 31)
        0xD3, 0x00,                         // offset
        0x40,                               // linha inicial 0
        0x8D, 0x14,                         // charge pump ligado
        0x20, 0x00,                         // endereçamento horizontal
        0xA1,                               // espelha colunas
        0xC8,                               // varredura COM invertida
        0xDA, (OLED_ALTURA == 64) ? 0x12 : 0x02,   // pinos COM
        0x81, 0xCF,                         // contraste
        0xD9, 0xF1,                         // pré-carga
        0xDB, 0x40,                         // VCOMH
        0xA4,                               // mostra a RAM
        0xA6,                               // modo normal (não invertido)
        0xAF                                // display ligado
    };
    err = oled_comandos(init, sizeof(init));
    if (err == ESP_OK) {
        oled_limpar();
        err = oled_atualizar();
    }
    return err;
}

void oled_limpar(void){
    memset(s_buffer, 0, sizeof(s_buffer));
}

void oled_escrever(int linha, int coluna, const char *texto){
    if (linha < 0 || linha >= OLED_LINHAS_TEXTO) {
        return;
    }
    int x = coluna * 6;
    for (; *texto && x <= OLED_LARGURA - 6; texto++, x += 6) {
        char c = *texto;
        if (c < 0x20 || c > 0x7E) {
            c = '?';
        }
        uint8_t *destino = &s_buffer[linha * OLED_LARGURA + x];
        memcpy(destino, fonte5x7[c - 0x20], 5);
        destino[5] = 0x00;   // espaço entre caracteres
    }
}

esp_err_t oled_atualizar(void){
    if (s_oled == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    const uint8_t janela[] = {
        0x21, 0, OLED_LARGURA - 1,           // colunas
        0x22, 0, (OLED_ALTURA / 8) - 1       // páginas
    };
    esp_err_t err = oled_comandos(janela, sizeof(janela));

    // Envia o buffer em blocos de 128 bytes (uma página por vez)
    uint8_t bloco[OLED_LARGURA + 1];
    bloco[0] = 0x40;   // byte de controle: dados
    for (int pagina = 0; pagina < OLED_ALTURA / 8 && err == ESP_OK; pagina++) {
        memcpy(&bloco[1], &s_buffer[pagina * OLED_LARGURA], OLED_LARGURA);
        err = i2c_master_transmit(s_oled, bloco, sizeof(bloco), I2C_TIMEOUT_MS);
    }
    return err;
}
