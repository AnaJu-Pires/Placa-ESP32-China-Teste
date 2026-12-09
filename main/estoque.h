/* estoque.h - água, cápsulas e estatísticas salvos na flash (NVS) */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef struct {
    int      agua_ml;
    int      capsulas;
    bool     preparando;      // fica salvo para saber se a placa reiniciou no meio do café
    uint32_t total_cafes;
    uint32_t total_agua_ml;
} estoque_t;

// Lê da flash. No primeiro uso (ou dado inválido), grava o estoque inicial.
esp_err_t estoque_iniciar(estoque_t *dados);

// Grava tudo junto, em um único registro.
esp_err_t estoque_salvar(const estoque_t *dados);
