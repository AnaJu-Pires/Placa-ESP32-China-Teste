/*
 * config_cafeteira.h - todos os numeros da cafeteira num lugar só
 * valores baseados nas maquinas de capsula (tipo Nespresso)
 */
#pragma once

// --- estoque ---
#define AGUA_MAX_ML          1000
#define CAPSULAS_MAX         5
#define AGUA_INICIAL_ML      600
#define CAPSULAS_INICIAIS    3
#define AGUA_PASSO_ML        200    // repoe de 200 em 200mL

// --- receitas (escolhe no pot) ---
// volume em mL e vazao em decimos de mL/s (p/ n usar float aqui)
// BT2 segurado = duplo (2x agua e 2x capsula)
#define RECEITA_QTD               4
#define RISTRETTO_ML              25
#define RISTRETTO_VAZAO_DECIMOS   15   // 1,5 mL/s ~17s
#define ESPRESSO_ML               40
#define ESPRESSO_VAZAO_DECIMOS    20   // 2,0 mL/s 20s
#define LUNGO_ML                  110
#define LUNGO_VAZAO_DECIMOS       25   // 2,5 mL/s 44s
#define AGUA_QUENTE_ML            150  // p/ cha, sem capsula
#define AGUA_QUENTE_VAZAO_DECIMOS 30   // 3,0 mL/s 50s

// --- extracao ---
#define PRE_INFUSAO_MS       5000   // pressuriza antes da 1a gota
#define VAZAO_MIN_DECIMOS    5      // 0,5 mL/s (min no pot)
#define VAZAO_MAX_DECIMOS    40     // 4,0 mL/s = PWM 100%
#define ACELERACAO_VAZAO     2.0f   // rampa da vazao (mL/s por s)
#define POT_CAPTURA_PCT      10     // pot só assume a vazao dps de mexer 10%
#define PASSO_GRAVACAO_ML    10     // salva na flash a cada 10mL

// --- aquecimento (modelo termico do bloco) ---
// bloco comeca na temp ambiente do DHT11
// dT/dt = P_resistencia*rele - K_perda*(T - T_amb) - resfriamento_pela_agua
#define TEMP_ALVO_C              86.0f   // temp de preparo
#define TEMP_MIN_PREPARO_C       84.0f   // abaixo disso n extrai
#define HISTERESE_C              2.0f    // liga em alvo-2, desliga no alvo
#define TEMP_PADRAO_C            25.0f   // se o DHT11 n responder
#define AQUECE_C_POR_S           2.8f    // ~25s de 25 a 86 C
#define PERDA_POR_S              0.004f  // perda p/ o ambiente (Newton)
#define AGUA_RESFRIA_C_POR_ML    0.6f    // agua fria esfria o bloco

// --- botoes e tempos ---
#define DEBOUNCE_MS          40
#define BT1_LONGO_MS         3000   // BT1 segurado = manutencao
#define BT2_LONGO_MS         1500   // BT2 segurado = duplo
#define TIMEOUT_INATIVO_MS   90000  // 90s parada = economia
#define PAGINA_VOLTA_MS      20000  // pagina de info volta sozinha
#define CAFE_PRONTO_TELA_MS  4000   // tempo da tela de cafe pronto

// --- LEDs (0=LED1 GPIO26, 1=LED2 GPIO27, 2=LED3 GPIO14) ---
#define LED_VERMELHO         0
#define LED_VERDE            1
#define LED_AZUL             2

// --- pot ---
#define POT_ESCALA           4096
#define POT_HISTERESE        150    // p/ n ficar pulando entre opcoes
#define AMOSTRAS_ADC         16

// --- checagens na compilacao ---
_Static_assert(AGUA_INICIAL_ML <= AGUA_MAX_ML, "agua inicial acima do tanque");
_Static_assert(CAPSULAS_INICIAIS <= CAPSULAS_MAX, "capsulas iniciais demais");
_Static_assert(2 * AGUA_QUENTE_ML <= AGUA_MAX_ML, "receita dupla maior que o tanque");
_Static_assert(2 * LUNGO_ML <= AGUA_MAX_ML, "receita dupla maior que o tanque");
_Static_assert(2 <= CAPSULAS_MAX, "receita dupla precisa de 2 capsulas");
_Static_assert(VAZAO_MAX_DECIMOS > VAZAO_MIN_DECIMOS, "faixa de vazao invertida");
_Static_assert(LUNGO_VAZAO_DECIMOS <= VAZAO_MAX_DECIMOS, "vazao acima da bomba");
_Static_assert(AMOSTRAS_ADC > 2, "a media descarta 2 amostras");
