/* carga_pwm.h - PWM da carga de potência (GPIO32 -> PC817 U1 -> MOSFET Q1 -> borne J5) */
#pragma once

#include "esp_err.h"

// O PC817 é lento (dezenas de us para desligar). Frequência baixa evita o MOSFET
// ficar muito tempo na região linear e esquentar.
#define CARGA_PWM_FREQ_HZ   200

esp_err_t carga_pwm_configurar(void);
void carga_pwm_definir_pct(int duty_pct);   // 0 a 100 %
