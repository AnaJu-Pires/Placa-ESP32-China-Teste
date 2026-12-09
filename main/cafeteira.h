/*
 * cafeteira.h - tipos e comunicacao entre as tasks (aula U2.4)
 *   xMutexEstado  (mutex)         protege a struct cafeteira_t
 *   xFilaEventos  (fila)          botoes/DIP/UART -> task_maquina
 *   xFilaSons     (fila)          qq task -> task_buzzer
 *   xSemaforoTela (sem. binario)  task_maquina avisa a task_oled p/ redesenhar
 * cada campo do estado tem 1 task q escreve, as outras só leem
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

// --- estados ---
typedef enum {
    EST_DESLIGADA = 0,  // DIP em OFF
    EST_ECO,            // modo economia (dormindo)
    EST_AQUECENDO,
    EST_PRONTA,
    EST_PREPARANDO,
    EST_CAFE_PRONTO,    // tela de comemoracao
    EST_ERRO,
    EST_MANUTENCAO,
} estado_maquina_t;

typedef enum { CAFE_RISTRETTO = 0, CAFE_ESPRESSO, CAFE_LUNGO, CAFE_AGUA_QUENTE } tipo_cafe_t;
typedef enum { FASE_PRESSURIZANDO = 0, FASE_EXTRAINDO } fase_preparo_t;
typedef enum { REPOR_AGUA = 0, REPOR_CAPSULAS } item_reposicao_t;

// paginas de info (BT1 troca)
typedef enum {
    PAG_PRINCIPAL = 0,
    PAG_AJUDA,
    PAG_ESTOQUE,
    PAG_SENSORES,
    PAG_ESTATISTICAS,
    PAG_RTOS,
    PAG_QTD
} pagina_t;

// motivos de erro (bits)
#define FALTA_AGUA      (1 << 0)
#define FALTA_CAPSULA   (1 << 1)
#define FALHA_NVS       (1 << 2)

// --- eventos p/ task_maquina ---
typedef enum {
    EVT_BT1_CLIQUE,
    EVT_BT1_LONGO,
    EVT_BT2_CLIQUE,
    EVT_BT2_LONGO,
    EVT_CHAVE_ON,
    EVT_CHAVE_OFF,
    EVT_CMD_ACORDAR,     // vem da UART (J4)
    EVT_CMD_DORMIR,
    EVT_CMD_PREPARAR,
    EVT_CMD_CANCELAR,
} tipo_evento_t;

typedef struct {
    tipo_evento_t tipo;
} evento_t;

// --- sons do buzzer ---
typedef enum {
    SOM_CLIQUE,
    SOM_LIGAR,
    SOM_DESLIGAR,
    SOM_PRONTA,
    SOM_CAFE_PRONTO,
    SOM_ERRO,
    SOM_CANCELAR,
    SOM_CONFIRMAR,
} som_t;

// --- estado compartilhado ---
typedef struct {
    // escrito pela task_maquina
    estado_maquina_t estado;
    tipo_cafe_t      cafe;
    bool             duplo;              // BT2 segurado
    pagina_t         pagina;
    bool             cafe_na_fila;       // pediu enquanto aquecia
    uint8_t          motivos_erro;       // FALTA_AGUA | FALTA_CAPSULA | FALHA_NVS
    int              agua_ml;
    int              capsulas;
    uint32_t         total_cafes;        // estatisticas (na flash)
    uint32_t         total_agua_ml;
    fase_preparo_t   fase;
    int              volume_alvo_ml;
    float            volume_ml;          // qto ja saiu
    float            vazao_ml_s;         // vazao atual (c/ rampa)
    float            vazao_alvo_ml_s;
    bool             vazao_pelo_pot;     // pot ta controlando a vazao?
    int              preparo_restante_s;
    item_reposicao_t item_repor;
    int              opcao_repor;        // qtd escolhida na manutencao
    int              inativo_restante_s; // p/ entrar em economia
    int64_t          ligada_desde_ms;
    bool             aquecimento_pedido; // true = task_aquecedor liga a resistencia
    int              bomba_duty_alvo;    // 0-100%, task_bomba aplica
    char             aviso[22];          // msg rapida no rodape do OLED
    int64_t          aviso_ate_ms;

    // task_aquecedor
    float  temp_bloco_c;
    float  temp_inicial_c;               // temp no inicio do aquecimento
    bool   rele_ligado;
    int    aquecimento_restante_s;

    // task_dht11
    bool     dht_valido;
    int      temp_ambiente_c;
    int      umidade_pct;
    uint32_t dht_falhas;

    // task_potenciometro
    int pot_bruto;                       // media 0-4095
    int pot_pct;                         // 0-100%

    // task_botoes
    bool chave_geral;                    // DIP em ON

    // task_bomba
    int bomba_duty;                      // duty atual (c/ rampa)

    // task_uart_ext
    uint32_t uart_linhas_enviadas;
    uint32_t uart_comandos;
} cafeteira_t;

extern QueueHandle_t     xFilaEventos;
extern QueueHandle_t     xFilaSons;
extern SemaphoreHandle_t xSemaforoTela;

void cafeteira_criar_recursos(void);

void cafeteira_bloquear(void);
void cafeteira_liberar(void);
cafeteira_t *cafeteira(void);              // usar só entre bloquear() e liberar()
void cafeteira_copiar(cafeteira_t *destino);

// atalhos (n bloqueiam)
void cafeteira_enviar_evento(tipo_evento_t tipo);
void cafeteira_tocar(som_t som);
void cafeteira_redesenhar(void);

// dados das receitas
const char *cafe_nome(tipo_cafe_t cafe);
int         cafe_volume_ml(tipo_cafe_t cafe);
float       cafe_vazao_ml_s(tipo_cafe_t cafe);
int         cafe_capsulas(tipo_cafe_t cafe);           // agua quente = 0
bool        cafe_pressuriza(tipo_cafe_t cafe);         // agua quente n pressuriza
const char *estado_nome(estado_maquina_t estado);

int64_t agora_ms(void);
