/* telas.h - desenha a tela certa para o estado atual da cafeteira */
#pragma once

#include <stdint.h>
#include "cafeteira.h"

void tela_abertura(uint32_t quadro);                       // animação de boot
void telas_desenhar(const cafeteira_t *c, uint32_t quadro);  // limpa o buffer e desenha
