// estoque.h - agua, capsulas e estatisticas na flash (NVS)
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef struct {
    int      agua_ml;
    int      capsulas;
    bool     preparando;      // p/ saber se reiniciou no meio do cafe
    uint32_t total_cafes;
    uint32_t total_agua_ml;
} estoque_t;

// le da flash (no 1o uso grava o inicial)
esp_err_t estoque_iniciar(estoque_t *dados);

// grava tudo de uma vez
esp_err_t estoque_salvar(const estoque_t *dados);
