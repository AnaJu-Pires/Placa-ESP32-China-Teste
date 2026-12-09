/*
 * cafeteira.h - tipos e recursos de comunicação entre as tasks
 *
 * Mecanismos do FreeRTOS usados (aula U2.4):
 *   - xMutexEstado   (mutex)            protege o estado compartilhado cafeteira_t
 *   - xFilaEventos   (fila)             botões, chave DIP e UART -> task_maquina
 *   - xFilaSons      (fila)             qualquer task -> task_buzzer
 *   - xSemaforoTela  (semáforo binário) task_maquina avisa a task_oled para redesenhar já
 *
 * Regra: cada campo do estado tem UMA task dona, que escreve nele. As outras só leem.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

// ---------------- estados da máquina ----------------
typedef enum {
    EST_DESLIGADA = 0,  // chave geral (DIP) em OFF
    EST_ECO,            // chave em ON, mas dormindo por inatividade (qualquer botão acorda)
    EST_AQUECENDO,
    EST_PRONTA,
    EST_PREPARANDO,
    EST_CAFE_PRONTO,    // comemoração de alguns segundos depois do café
    EST_ERRO,
    EST_MANUTENCAO,
} estado_maquina_t;

typedef enum { CAFE_RISTRETTO = 0, CAFE_ESPRESSO, CAFE_LUNGO, CAFE_AGUA_QUENTE } tipo_cafe_t;
typedef enum { FASE_PRESSURIZANDO = 0, FASE_EXTRAINDO } fase_preparo_t;
typedef enum { REPOR_AGUA = 0, REPOR_CAPSULAS } item_reposicao_t;

// Páginas de informação (BT1 curto troca)
typedef enum {
    PAG_PRINCIPAL = 0,
    PAG_AJUDA,
    PAG_ESTOQUE,
    PAG_SENSORES,
    PAG_ESTATISTICAS,
    PAG_RTOS,
    PAG_QTD
} pagina_t;

// Motivos de erro (bits)
#define FALTA_AGUA      (1 << 0)
#define FALTA_CAPSULA   (1 << 1)
#define FALHA_NVS       (1 << 2)

// ---------------- eventos para a task_maquina ----------------
typedef enum {
    EVT_BT1_CLIQUE,
    EVT_BT1_LONGO,
    EVT_BT2_CLIQUE,
    EVT_BT2_LONGO,
    EVT_CHAVE_ON,
    EVT_CHAVE_OFF,
    EVT_CMD_ACORDAR,     // comandos que chegam pela UART do J4
    EVT_CMD_DORMIR,
    EVT_CMD_PREPARAR,
    EVT_CMD_CANCELAR,
} tipo_evento_t;

typedef struct {
    tipo_evento_t tipo;
} evento_t;

// ---------------- sons do buzzer ativo ----------------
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

// ---------------- estado compartilhado ----------------
typedef struct {
    // task_maquina
    estado_maquina_t estado;
    tipo_cafe_t      cafe;
    bool             duplo;              // receita dupla (BT2 segurado)
    pagina_t         pagina;
    bool             cafe_na_fila;       // pedido durante o aquecimento
    uint8_t          motivos_erro;       // FALTA_AGUA | FALTA_CAPSULA | FALHA_NVS
    int              agua_ml;
    int              capsulas;
    uint32_t         total_cafes;        // estatísticas (salvas na flash)
    uint32_t         total_agua_ml;
    fase_preparo_t   fase;
    int              volume_alvo_ml;
    float            volume_ml;          // já extraído no café atual
    float            vazao_ml_s;         // vazão instantânea (rampa)
    float            vazao_alvo_ml_s;
    bool             vazao_pelo_pot;     // o pot assumiu o controle da vazão?
    int              pressao_bar;
    int              preparo_restante_s;
    item_reposicao_t item_repor;
    int              opcao_repor;        // quantidade escolhida na manutenção
    int              inativo_restante_s; // contagem para desligar sozinha
    int64_t          ligada_desde_ms;
    bool             aquecimento_pedido; // a task_aquecedor liga a resistência quando true
    int              bomba_duty_alvo;    // 0..100 %, aplicado pela task_bomba
    char             aviso[22];          // mensagem rápida no rodapé do OLED
    int64_t          aviso_ate_ms;

    // task_aquecedor (modelo térmico + relé)
    float  temp_bloco_c;
    float  temp_inicial_c;               // de onde partiu o último aquecimento (DHT11)
    bool   rele_ligado;
    int    aquecimento_restante_s;

    // task_dht11
    bool     dht_valido;
    int      temp_ambiente_c;
    int      umidade_pct;
    uint32_t dht_falhas;

    // task_potenciometro
    int pot_bruto;                       // média 0..4095
    int pot_pct;                         // 0..100 %

    // task_botoes
    bool chave_geral;                    // chave DIP SW3 em ON

    // task_bomba
    int bomba_duty;                      // duty aplicado agora (com rampa)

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
cafeteira_t *cafeteira(void);              // só use entre bloquear() e liberar()
void cafeteira_copiar(cafeteira_t *destino);

// Atalhos (não bloqueiam quem chama)
void cafeteira_enviar_evento(tipo_evento_t tipo);
void cafeteira_tocar(som_t som);
void cafeteira_redesenhar(void);

// Dados das receitas
const char *cafe_nome(tipo_cafe_t cafe);
int         cafe_volume_ml(tipo_cafe_t cafe);
float       cafe_vazao_ml_s(tipo_cafe_t cafe);
int         cafe_capsulas(tipo_cafe_t cafe);           // 0 para água quente
bool        cafe_pressuriza(tipo_cafe_t cafe);         // água quente não pressuriza
const char *estado_nome(estado_maquina_t estado);

int64_t agora_ms(void);
