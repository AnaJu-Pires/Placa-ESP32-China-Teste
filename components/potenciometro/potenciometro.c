/* potenciometro.c - ADC oneshot (ESP-IDF v5.x) com calibração por ajuste de reta (eFuse) */
#include <stdbool.h>
#include "potenciometro.h"
#include "placa_pinos.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_log.h"

#define POT_ADC_UNIT     ADC_UNIT_1
#define POT_ADC_CHANNEL  ADC_CHANNEL_6        // GPIO34
#define POT_ADC_ATTEN    ADC_ATTEN_DB_12      // faixa de ~0 a 3,1 V

static const char *TAG = "potenciometro";

static adc_oneshot_unit_handle_t s_adc1_handle = NULL;
static adc_cali_handle_t         s_cali_handle = NULL;
static bool                      s_calibrado   = false;

esp_err_t potenciometro_configurar(void){
    adc_oneshot_unit_init_cfg_t init_config = {
        .unit_id  = POT_ADC_UNIT,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    esp_err_t err = adc_oneshot_new_unit(&init_config, &s_adc1_handle);
    if (err != ESP_OK) {
        return err;
    }

    adc_oneshot_chan_cfg_t chan_config = {
        .atten    = POT_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_12,
    };
    err = adc_oneshot_config_channel(s_adc1_handle, POT_ADC_CHANNEL, &chan_config);
    if (err != ESP_OK) {
        return err;
    }

#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    adc_cali_line_fitting_config_t cali_config = {
        .unit_id  = POT_ADC_UNIT,
        .atten    = POT_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_12,
    };
    if (adc_cali_create_scheme_line_fitting(&cali_config, &s_cali_handle) == ESP_OK) {
        s_calibrado = true;
    }
#endif
    if (!s_calibrado) {
        ESP_LOGW(TAG, "Calibracao do ADC indisponivel: tensao sera estimada");
    }
    return ESP_OK;
}

esp_err_t potenciometro_ler(int *valor_bruto, int *tensao_mv){
    int bruto = 0;
    esp_err_t err = adc_oneshot_read(s_adc1_handle, POT_ADC_CHANNEL, &bruto);
    if (err != ESP_OK) {
        return err;
    }
    *valor_bruto = bruto;

    if (s_calibrado) {
        err = adc_cali_raw_to_voltage(s_cali_handle, bruto, tensao_mv);
    } else {
        *tensao_mv = (bruto * 3100) / POT_VALOR_MAXIMO;
    }
    return err;
}
