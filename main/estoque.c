/*
 * estoque.c - persistência na NVS (mesma ideia do projeto cafeteira-esp32-adaptada)
 *
 * Um único registro (blob) com versão: água, cápsulas, preparo em andamento e
 * estatísticas. O estoque da RAM só muda depois que a gravação deu certo.
 * Só a task_maquina chama estas funções.
 */
#include <stdio.h>
#include "estoque.h"
#include "config_cafeteira.h"
#include "nvs.h"
#include "nvs_flash.h"

#define NVS_ESPACO    "cafeteira"
#define NVS_CHAVE     "dados"
#define VERSAO_DADOS  2

typedef struct {
    uint32_t versao;
    int32_t  agua_ml;
    int32_t  capsulas;
    uint32_t preparando;
    uint32_t total_cafes;
    uint32_t total_agua_ml;
} registro_t;

static bool dados_validos(const registro_t *r){
    return r->versao == VERSAO_DADOS &&
           r->agua_ml >= 0 && r->agua_ml <= AGUA_MAX_ML &&
           r->capsulas >= 0 && r->capsulas <= CAPSULAS_MAX &&
           r->preparando <= 1;
}

static void estoque_inicial(estoque_t *dados){
    *dados = (estoque_t){ .agua_ml = AGUA_INICIAL_ML, .capsulas = CAPSULAS_INICIAIS };
}

esp_err_t estoque_salvar(const estoque_t *dados){
    registro_t registro = {
        .versao        = VERSAO_DADOS,
        .agua_ml       = dados->agua_ml,
        .capsulas      = dados->capsulas,
        .preparando    = dados->preparando ? 1 : 0,
        .total_cafes   = dados->total_cafes,
        .total_agua_ml = dados->total_agua_ml,
    };
    nvs_handle_t memoria;
    esp_err_t erro = nvs_open(NVS_ESPACO, NVS_READWRITE, &memoria);
    if (erro != ESP_OK) {
        return erro;
    }
    erro = nvs_set_blob(memoria, NVS_CHAVE, &registro, sizeof(registro));
    if (erro == ESP_OK) {
        erro = nvs_commit(memoria);
    }
    nvs_close(memoria);
    return erro;
}

esp_err_t estoque_iniciar(estoque_t *dados){
    esp_err_t erro = nvs_flash_init();
    if (erro == ESP_ERR_NVS_NO_FREE_PAGES || erro == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        printf("[NVS] Particao incompativel. Formatando.\n");
        erro = nvs_flash_erase();
        if (erro == ESP_OK) {
            erro = nvs_flash_init();
        }
    }
    if (erro != ESP_OK) {
        return erro;
    }

    nvs_handle_t memoria;
    erro = nvs_open(NVS_ESPACO, NVS_READWRITE, &memoria);
    if (erro != ESP_OK) {
        return erro;
    }
    registro_t registro = {0};
    size_t tamanho = sizeof(registro);
    erro = nvs_get_blob(memoria, NVS_CHAVE, &registro, &tamanho);
    nvs_close(memoria);

    // Primeiro uso, registro de outra versão ou dado corrompido: volta ao inicial
    if (erro != ESP_OK || tamanho != sizeof(registro) || !dados_validos(&registro)) {
        if (erro != ESP_OK && erro != ESP_ERR_NVS_NOT_FOUND &&
            erro != ESP_ERR_NVS_INVALID_LENGTH) {
            return erro;
        }
        estoque_inicial(dados);
        printf("[NVS] Sem dados validos: criando estoque inicial.\n");
        return estoque_salvar(dados);
    }

    dados->agua_ml       = registro.agua_ml;
    dados->capsulas      = registro.capsulas;
    dados->preparando    = registro.preparando == 1;
    dados->total_cafes   = registro.total_cafes;
    dados->total_agua_ml = registro.total_agua_ml;
    printf("[NVS] Estoque recuperado: %d mL, %d capsulas, %lu cafes feitos.\n",
           dados->agua_ml, dados->capsulas, (unsigned long)dados->total_cafes);
    return ESP_OK;
}
