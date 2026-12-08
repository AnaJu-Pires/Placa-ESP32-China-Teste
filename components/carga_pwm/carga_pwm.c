/* carga_pwm.c - LEDC gerando o PWM da carga. Nível alto no GPIO = MOSFET conduzindo (não invertido). */
#include "carga_pwm.h"
#include "placa_pinos.h"
#include "driver/ledc.h"

#define CARGA_LEDC_MODO      LEDC_LOW_SPEED_MODE
#define CARGA_LEDC_TIMER     LEDC_TIMER_0
#define CARGA_LEDC_CANAL     LEDC_CHANNEL_0
#define CARGA_LEDC_RESOLUCAO LEDC_TIMER_10_BIT
#define CARGA_DUTY_MAXIMO    1023

esp_err_t carga_pwm_configurar(void){
    ledc_timer_config_t ledc_timer = {
        .speed_mode      = CARGA_LEDC_MODO,
        .duty_resolution = CARGA_LEDC_RESOLUCAO,
        .timer_num       = CARGA_LEDC_TIMER,
        .freq_hz         = CARGA_PWM_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK
    };
    esp_err_t err = ledc_timer_config(&ledc_timer);
    if (err != ESP_OK) {
        return err;
    }

    ledc_channel_config_t ledc_channel = {
        .speed_mode = CARGA_LEDC_MODO,
        .channel    = CARGA_LEDC_CANAL,
        .timer_sel  = CARGA_LEDC_TIMER,
        .intr_type  = LEDC_INTR_DISABLE,
        .gpio_num   = PINO_PWM_CARGA,
        .duty       = 0,               // carga começa desligada
        .hpoint     = 0
    };
    return ledc_channel_config(&ledc_channel);
}

void carga_pwm_definir_pct(int duty_pct){
    if (duty_pct < 0)   duty_pct = 0;
    if (duty_pct > 100) duty_pct = 100;
    uint32_t duty = (uint32_t)(duty_pct * CARGA_DUTY_MAXIMO) / 100;
    ledc_set_duty(CARGA_LEDC_MODO, CARGA_LEDC_CANAL, duty);
    ledc_update_duty(CARGA_LEDC_MODO, CARGA_LEDC_CANAL);
}
