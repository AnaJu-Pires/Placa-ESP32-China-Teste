/*
 * config_cafeteira.h - todos os números da cafeteira em um lugar só.
 *
 * A referência é a linha Nespresso Original (mesmos valores do projeto
 * cafeteira-esp32-adaptada), agora com vazão em mL/s, receitas com vazão própria
 * e modelo térmico do thermoblock alimentado pelo DHT11.
 */
#pragma once

// ---------------- estoque ----------------
#define AGUA_MAX_ML          1000
#define CAPSULAS_MAX         5
#define AGUA_INICIAL_ML      600
#define CAPSULAS_INICIAIS    3
#define AGUA_PASSO_ML        200    // reposição de água de 200 em 200 mL

// ---------------- receitas (escolhidas pelo potenciômetro) ----------------
// volume em mL e vazão nominal da bomba em mL/s (décimos para evitar float no config)
#define RECEITA_QTD               3
#define RISTRETTO_ML              25
#define RISTRETTO_VAZAO_DECIMOS   15   // 1,5 mL/s -> ~17 s de extração
#define ESPRESSO_ML               40
#define ESPRESSO_VAZAO_DECIMOS    20   // 2,0 mL/s -> 20 s (igual ao projeto original)
#define LUNGO_ML                  110
#define LUNGO_VAZAO_DECIMOS       25   // 2,5 mL/s -> 44 s

// ---------------- extração ----------------
#define PRE_INFUSAO_MS       5000   // bomba pressurizando a cápsula antes da 1ª gota
#define PRESSAO_MAX_BAR      15     // pressão nominal da bomba (Nespresso: 19 bar de pico)
#define VAZAO_MIN_DECIMOS    5      // 0,5 mL/s: limite do ajuste pelo potenciômetro
#define VAZAO_MAX_DECIMOS    40     // 4,0 mL/s: vazão com a bomba a 100 % de PWM
#define ACELERACAO_VAZAO     2.0f   // mL/s por segundo: a vazão sobe/desce suave (rampa)
#define POT_CAPTURA_PCT      10     // o pot só controla a vazão depois de mexer 10 %
#define PASSO_GRAVACAO_ML    10     // grava a água na flash a cada 10 mL extraídos

// ---------------- aquecimento (modelo térmico do thermoblock) ----------------
// O bloco começa na temperatura AMBIENTE medida pelo DHT11.
// dT/dt = P_resistencia*rele - K_perda*(T - T_amb) - resfriamento_pela_agua
#define TEMP_ALVO_C              86.0f   // temperatura de preparo (Nespresso)
#define TEMP_MIN_PREPARO_C       84.0f   // abaixo disso não extrai
#define HISTERESE_C              2.0f    // termostato: liga abaixo de alvo-2, desliga no alvo
#define TEMP_PADRAO_C            25.0f   // usada se o DHT11 não responder
#define AQUECE_C_POR_S           2.8f    // resistência ligada: ~25 s de 25 a 86 °C
#define PERDA_POR_S              0.004f  // perda para o ambiente (lei de Newton)
#define AGUA_RESFRIA_C_POR_ML    0.6f    // cada mL de água fria que passa esfria o bloco

// ---------------- botões, chave e inatividade ----------------
#define DEBOUNCE_MS          40
#define BT1_LONGO_MS         3000   // BT1 segurado: manutenção
#define BT2_LONGO_MS         1200   // BT2 segurado: troca a página de informações
#define TIMEOUT_INATIVO_MS   90000  // desliga sozinha após 90 s parada
#define CAFE_PRONTO_TELA_MS  4000   // tela de comemoração depois do café

// ---------------- potenciômetro ----------------
#define POT_ESCALA           4096
#define POT_HISTERESE        150    // margem para não oscilar entre duas opções
#define AMOSTRAS_ADC         16

// ---------------- conferências em tempo de compilação ----------------
_Static_assert(AGUA_INICIAL_ML <= AGUA_MAX_ML, "agua inicial acima do tanque");
_Static_assert(CAPSULAS_INICIAIS <= CAPSULAS_MAX, "capsulas iniciais demais");
_Static_assert(LUNGO_ML <= AGUA_MAX_ML, "receita maior que o tanque");
_Static_assert(VAZAO_MAX_DECIMOS > VAZAO_MIN_DECIMOS, "faixa de vazao invertida");
_Static_assert(LUNGO_VAZAO_DECIMOS <= VAZAO_MAX_DECIMOS, "vazao acima da bomba");
_Static_assert(AMOSTRAS_ADC > 2, "a media descarta 2 amostras");
