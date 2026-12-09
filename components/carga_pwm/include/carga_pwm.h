// carga_pwm.h - PWM da carga (GPIO32 -> PC817 -> MOSFET Q1 -> J5)
#pragma once

#include "esp_err.h"

// freq baixa pq o PC817 é lento, senao o MOSFET esquenta
#define CARGA_PWM_FREQ_HZ   200

esp_err_t carga_pwm_configurar(void);
void carga_pwm_definir_pct(int duty_pct);   // 0 a 100%
