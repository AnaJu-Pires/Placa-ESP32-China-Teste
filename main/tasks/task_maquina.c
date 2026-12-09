/*
 * task_maquina - máquina de estados da cafeteira (o "cérebro")
 *
 * Fica bloqueada na xFilaEventos por no máximo 50 ms: reage na hora a um botão,
 * à chave DIP ou a um comando da UART e, a cada 50 ms, atualiza o que depende
 * do tempo (aquecimento, extração, inatividade). Nunca mexe direto em GPIO:
 * só escreve no estado compartilhado e as tasks dos periféricos aplicam.
 *
 *   DESLIGADA --chave DIP ON--> AQUECENDO --86 °C--> PRONTA --BT2--> PREPARANDO
 *   PREPARANDO --fim--> CAFE_PRONTO --4 s--> PRONTA
 *   PRONTA --BT2 sem água/cápsula--> ERRO --repôs--> PRONTA
 *   PRONTA/AQUECENDO/ERRO --BT1 3 s--> MANUTENCAO --BT1 3 s--> PRONTA/AQUECENDO
 *   PRONTA/ERRO/MANUTENCAO --90 s parada--> ECO --qualquer botão--> AQUECENDO/PRONTA
 *   qualquer estado --chave DIP OFF--> DESLIGADA
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_err.h"
#include "tarefas.h"
#include "cafeteira.h"
#include "config_cafeteira.h"
#include "estoque.h"

#define PERIODO_MAQUINA_MS  50

// ---------------- dados privados da máquina ----------------
static cafeteira_t m;              // cópia de trabalho; publicada no fim de cada ciclo
static estoque_t   estoque;
static bool        falha_nvs = false;
static int         volume_gravado = 0;     // água do café atual já descontada na flash
static int         pot_inicio_pct = 0;     // posição do pot quando o café começou
static int64_t     inicio_fase_ms = 0;
static int64_t     cafe_pronto_ate_ms = 0;
static int64_t     ultima_atividade_ms = 0;
static int64_t     pagina_ate_ms = 0;
static int         zona_cafe = CAFE_ESPRESSO;

// ---------------- utilidades ----------------

static void aviso(const char *texto){
    strncpy(m.aviso, texto, sizeof(m.aviso) - 1);
    m.aviso[sizeof(m.aviso) - 1] = '\0';
    m.aviso_ate_ms = agora_ms() + 2000;
    printf("[AVISO] %s\n", texto);
}

static void mudar_estado(estado_maquina_t novo){
    if (m.estado != novo) {
        printf("[ESTADO] %s -> %s\n", estado_nome(m.estado), estado_nome(novo));
        m.estado = novo;
        m.pagina = PAG_PRINCIPAL;
    }
}

static void mostrar_estoque(void){
    printf("[ESTOQUE] Agua: %d/%d mL | Capsulas: %d/%d | Cafes feitos: %lu\n",
           estoque.agua_ml, AGUA_MAX_ML, estoque.capsulas, CAPSULAS_MAX,
           (unsigned long)estoque.total_cafes);
}

// Só troca o estoque da RAM se o novo valor foi gravado na flash
static bool confirmar_estoque(estoque_t novo){
    esp_err_t erro = estoque_salvar(&novo);
    if (erro != ESP_OK) {
        falha_nvs = true;
        printf("[ERRO] Falha ao gravar na NVS: %s. Reinicie a placa.\n", esp_err_to_name(erro));
        m.bomba_duty_alvo = 0;
        mudar_estado(EST_ERRO);
        cafeteira_tocar(SOM_ERRO);
        return false;
    }
    estoque = novo;
    return true;
}

// Quanto o pedido gasta: a receita dupla usa o dobro de água e de cápsulas
static int volume_pedido(bool duplo)   { return cafe_volume_ml(m.cafe) * (duplo ? 2 : 1); }
static int capsulas_pedido(bool duplo) { return cafe_capsulas(m.cafe) * (duplo ? 2 : 1); }

static uint8_t motivos_falta(bool duplo){
    uint8_t motivos = 0;
    if (falha_nvs)                                     motivos |= FALHA_NVS;
    if (estoque.capsulas < capsulas_pedido(duplo))     motivos |= FALTA_CAPSULA;
    if (estoque.agua_ml < volume_pedido(duplo))        motivos |= FALTA_AGUA;
    return motivos;
}

// Escolhe uma de n opções pela posição do pot, com histerese para não oscilar
static int pot_zona(int n, int atual){
    int pot = m.pot_bruto;
    int zona = atual;
    if (zona < 0 || zona >= n) {
        zona = pot * n / POT_ESCALA;
        if (zona >= n) zona = n - 1;
    }
    while (zona < n - 1 && pot > (zona + 1) * POT_ESCALA / n + POT_HISTERESE) zona++;
    while (zona > 0 && pot < zona * POT_ESCALA / n - POT_HISTERESE) zona--;
    return zona;
}

// ---------------- energia ----------------

static void ligar(void){
    if (!m.chave_geral) {
        aviso("Ligue a chave DIP");
        cafeteira_tocar(SOM_ERRO);
        return;
    }
    if (falha_nvs) {
        aviso("Falha na flash");
        cafeteira_tocar(SOM_ERRO);
        return;
    }
    zona_cafe = pot_zona(RECEITA_QTD, -1);
    m.cafe = (tipo_cafe_t)zona_cafe;
    m.aquecimento_pedido = true;
    m.ligada_desde_ms = agora_ms();
    m.cafe_na_fila = false;
    printf("\n=========== CAFETEIRA LIGADA ===========\n");
    printf("[AQUECER] Agua inicial: %.1f C (%s) -> alvo %.0f C\n", m.temp_bloco_c,
           m.dht_valido ? "DHT11" : "padrao", TEMP_ALVO_C);
    mostrar_estoque();
    cafeteira_tocar(SOM_LIGAR);
    // Religou logo depois de desligar: o bloco ainda está quente
    mudar_estado(m.temp_bloco_c >= TEMP_MIN_PREPARO_C ? EST_PRONTA : EST_AQUECENDO);
}

static void cancelar_preparo(void);

// Desliga a resistência e a bomba. 'destino' = DESLIGADA (chave OFF) ou ECO (dormindo)
static void desligar(estado_maquina_t destino, const char *motivo){
    if (m.estado == EST_PREPARANDO) {
        cancelar_preparo();
    }
    m.aquecimento_pedido = false;
    m.bomba_duty_alvo = 0;
    m.vazao_ml_s = 0;
    m.cafe_na_fila = false;
    mudar_estado(destino);
    printf("[ENERGIA] %s: %s\n", destino == EST_ECO ? "Modo economia" : "Desligada", motivo);
    cafeteira_tocar(SOM_DESLIGAR);
}

// ---------------- preparo ----------------

static void iniciar_preparo(bool duplo){
    m.duplo = duplo;
    m.motivos_erro = motivos_falta(duplo);
    if (m.motivos_erro) {
        printf("[RECUSADO] Nao da para fazer %s%s:%s%s%s\n", cafe_nome(m.cafe), duplo ? " DUPLO" : "",
               (m.motivos_erro & FALTA_AGUA) ? " falta agua" : "",
               (m.motivos_erro & FALTA_CAPSULA) ? " sem capsula" : "",
               (m.motivos_erro & FALHA_NVS) ? " falha NVS" : "");
        mudar_estado(EST_ERRO);
        cafeteira_tocar(SOM_ERRO);
        return;
    }
    // A cápsula é descontada ao iniciar; a água, durante a extração
    estoque_t novo = estoque;
    novo.capsulas -= capsulas_pedido(duplo);
    novo.preparando = true;
    if (!confirmar_estoque(novo)) {
        return;
    }
    m.volume_alvo_ml  = volume_pedido(duplo);
    m.volume_ml       = 0;
    m.vazao_ml_s      = 0;
    m.vazao_alvo_ml_s = cafe_vazao_ml_s(m.cafe);
    m.vazao_pelo_pot  = false;
    m.pressao_bar     = 0;
    m.fase            = cafe_pressuriza(m.cafe) ? FASE_PRESSURIZANDO : FASE_EXTRAINDO;
    volume_gravado    = 0;
    pot_inicio_pct    = m.pot_pct;
    inicio_fase_ms    = agora_ms();
    mudar_estado(EST_PREPARANDO);
    printf("\n========== PREPARANDO %s%s ==========\n", cafe_nome(m.cafe), duplo ? " DUPLO" : "");
    printf("[PREPARO] %d mL a %.1f mL/s, %d capsula(s).\n",
           m.volume_alvo_ml, m.vazao_alvo_ml_s, capsulas_pedido(duplo));
    cafeteira_tocar(SOM_CONFIRMAR);
}

static void cancelar_preparo(void){
    int volume_final = (int)m.volume_ml;
    estoque_t novo = estoque;
    novo.agua_ml      -= volume_final - volume_gravado;
    novo.total_agua_ml += volume_final;
    novo.preparando    = false;
    if (!confirmar_estoque(novo)) {
        return;
    }
    m.bomba_duty_alvo = 0;
    m.vazao_ml_s = 0;
    printf("[CANCELADO] Cafe interrompido em %d/%d mL.\n", volume_final, m.volume_alvo_ml);
    mostrar_estoque();
    aviso("Cafe cancelado");
    cafeteira_tocar(SOM_CANCELAR);
    mudar_estado(EST_PRONTA);
}

static void terminar_preparo(void){
    estoque_t novo = estoque;
    novo.agua_ml      -= m.volume_alvo_ml - volume_gravado;
    novo.total_cafes++;
    novo.total_agua_ml += m.volume_alvo_ml;
    novo.preparando    = false;
    if (!confirmar_estoque(novo)) {
        return;
    }
    m.volume_ml = m.volume_alvo_ml;
    m.vazao_ml_s = 0;
    m.bomba_duty_alvo = 0;
    cafe_pronto_ate_ms = agora_ms() + CAFE_PRONTO_TELA_MS;
    printf("[PRONTO] %s pronto! (%lu cafes no total)\n", cafe_nome(m.cafe),
           (unsigned long)estoque.total_cafes);
    mostrar_estoque();
    cafeteira_tocar(SOM_CAFE_PRONTO);
    mudar_estado(EST_CAFE_PRONTO);
}

static void atualizar_preparo(float dt_s){
    int64_t agora = agora_ms();

    if (m.fase == FASE_PRESSURIZANDO) {
        int64_t passou = agora - inicio_fase_ms;
        m.pressao_bar     = (int)(PRESSAO_MAX_BAR * passou / PRE_INFUSAO_MS);
        m.bomba_duty_alvo = 60;
        m.preparo_restante_s = (int)((PRE_INFUSAO_MS - passou) / 1000) +
                               (int)(m.volume_alvo_ml / m.vazao_alvo_ml_s) + 1;
        if (passou >= PRE_INFUSAO_MS) {
            m.fase = FASE_EXTRAINDO;
            inicio_fase_ms = agora;
            printf("[PREPARO] Primeira gota! Extraindo...\n");
        }
        return;
    }

    // Vazão em mL/s: segue a receita, ou o pot depois que ele for mexido
    if (!m.vazao_pelo_pot && abs(m.pot_pct - pot_inicio_pct) >= POT_CAPTURA_PCT) {
        m.vazao_pelo_pot = true;
        aviso("Vazao no POT");
    }
    if (m.vazao_pelo_pot) {
        m.vazao_alvo_ml_s = (VAZAO_MIN_DECIMOS +
                             (VAZAO_MAX_DECIMOS - VAZAO_MIN_DECIMOS) * m.pot_pct / 100) / 10.0f;
    }
    // Rampa: a vazão real não muda de uma vez (a bomba tem inércia)
    float passo = ACELERACAO_VAZAO * dt_s;
    if (m.vazao_ml_s < m.vazao_alvo_ml_s) {
        m.vazao_ml_s = (m.vazao_ml_s + passo > m.vazao_alvo_ml_s) ? m.vazao_alvo_ml_s : m.vazao_ml_s + passo;
    } else {
        m.vazao_ml_s = (m.vazao_ml_s - passo < m.vazao_alvo_ml_s) ? m.vazao_alvo_ml_s : m.vazao_ml_s - passo;
    }
    m.volume_ml      += m.vazao_ml_s * dt_s;               // integra mL/s no tempo
    m.bomba_duty_alvo = (int)(m.vazao_alvo_ml_s * 1000) / VAZAO_MAX_DECIMOS;   // % do PWM
    m.pressao_bar     = 9 + (int)(m.vazao_ml_s * 1.5f);
    float falta = m.volume_alvo_ml - m.volume_ml;
    m.preparo_restante_s = (int)(falta / (m.vazao_alvo_ml_s > 0.1f ? m.vazao_alvo_ml_s : 0.1f) + 0.99f);

    // A cada 10 mL grava na flash: se a placa reiniciar, a conta da água erra < 10 mL
    while (m.volume_ml >= volume_gravado + PASSO_GRAVACAO_ML &&
           volume_gravado + PASSO_GRAVACAO_ML < m.volume_alvo_ml) {
        estoque_t novo = estoque;
        novo.agua_ml -= PASSO_GRAVACAO_ML;
        if (!confirmar_estoque(novo)) {
            return;
        }
        volume_gravado += PASSO_GRAVACAO_ML;
        printf("[EXTRACAO] %d/%d mL | %.1f mL/s | bloco %.1f C | agua %d mL\n",
               volume_gravado, m.volume_alvo_ml, m.vazao_ml_s, m.temp_bloco_c, estoque.agua_ml);
    }
    if (m.volume_ml >= m.volume_alvo_ml) {
        terminar_preparo();
    }
}

// ---------------- fila do aquecimento ----------------

static void alternar_fila(bool duplo){
    if (m.cafe_na_fila) {
        m.cafe_na_fila = false;
        aviso("Saiu da fila");
        cafeteira_tocar(SOM_CANCELAR);
        return;
    }
    if (motivos_falta(duplo)) {
        aviso((motivos_falta(duplo) & FALTA_CAPSULA) ? "Capsula insuficiente" : "Agua insuficiente");
        cafeteira_tocar(SOM_ERRO);
        return;
    }
    m.cafe_na_fila = true;
    m.duplo = duplo;
    aviso(duplo ? "Duplo na fila!" : "Cafe na fila!");
    cafeteira_tocar(SOM_CONFIRMAR);
}

// ---------------- manutenção ----------------

static int espaco_livre(void){
    return m.item_repor == REPOR_AGUA ? AGUA_MAX_ML - estoque.agua_ml
                                      : CAPSULAS_MAX - estoque.capsulas;
}

static int opcoes_reposicao(void){
    int livre = espaco_livre();
    return m.item_repor == REPOR_AGUA ? (livre + AGUA_PASSO_ML - 1) / AGUA_PASSO_ML : livre;
}

static int valor_opcao(int zona){
    if (m.item_repor == REPOR_CAPSULAS) return zona + 1;
    int valor = (zona + 1) * AGUA_PASSO_ML;
    int livre = espaco_livre();
    return valor > livre ? livre : valor;
}

static int zona_repo = 0;

static void escolher_reposicao(bool com_historico){
    int n = opcoes_reposicao();
    zona_repo = n == 0 ? 0 : pot_zona(n, com_historico ? zona_repo : -1);
    m.opcao_repor = n == 0 ? 0 : valor_opcao(zona_repo);
}

static void entrar_manutencao(void){
    if (falha_nvs) {
        aviso("Flash com falha");
        cafeteira_tocar(SOM_ERRO);
        return;
    }
    m.cafe_na_fila = false;
    m.item_repor = REPOR_AGUA;
    escolher_reposicao(false);
    mudar_estado(EST_MANUTENCAO);
    printf("[MANUTENCAO] BT1: troca item | POT: quantidade | BT2: confirma | BT1 3 s: sai\n");
    cafeteira_tocar(SOM_CONFIRMAR);
}

static void sair_manutencao(void){
    mudar_estado(m.temp_bloco_c >= TEMP_ALVO_C - 0.5f ? EST_PRONTA : EST_AQUECENDO);
    mostrar_estoque();
    cafeteira_tocar(SOM_CONFIRMAR);
}

static void reabastecer(void){
    if (opcoes_reposicao() == 0) {
        aviso(m.item_repor == REPOR_AGUA ? "Tanque cheio" : "Capsulas cheias");
        cafeteira_tocar(SOM_ERRO);
        return;
    }
    int quantidade = valor_opcao(zona_repo);
    estoque_t novo = estoque;
    if (m.item_repor == REPOR_AGUA) novo.agua_ml  += quantidade;
    else                            novo.capsulas += quantidade;
    if (!confirmar_estoque(novo)) {
        return;
    }
    char texto[22];
    snprintf(texto, sizeof(texto), m.item_repor == REPOR_AGUA ? "+%d mL de agua" : "+%d capsula(s)",
             quantidade);
    aviso(texto);
    mostrar_estoque();
    escolher_reposicao(false);
    cafeteira_tocar(SOM_CONFIRMAR);
}

// ---------------- eventos ----------------

static void proxima_pagina(void){
    m.pagina = (pagina_t)((m.pagina + 1) % PAG_QTD);
    pagina_ate_ms = agora_ms() + PAGINA_VOLTA_MS;
    cafeteira_tocar(SOM_CLIQUE);
}

/*
 * Controles:
 *   Chave DIP ON/OFF  liga / desliga de verdade (corta resistência e bomba na hora)
 *   BT1 curto         próxima página de informação | cancela o café | troca o item da manutenção
 *   BT1 3 s           entra / sai da manutenção
 *   BT2 curto         faz a receita (aquecendo: põe na fila) | confirma a reposição
 *   BT2 1,5 s         faz a receita DUPLA (2x água e 2x cápsulas)
 *   Qualquer botão    acorda do modo economia
 */
static void tratar_evento(tipo_evento_t evt){
    ultima_atividade_ms = agora_ms();

    // Chave geral: vale em qualquer estado
    if (evt == EVT_CHAVE_OFF) {
        if (m.estado != EST_DESLIGADA) desligar(EST_DESLIGADA, "chave geral OFF");
        return;
    }
    if (evt == EVT_CHAVE_ON) {
        if (m.estado == EST_DESLIGADA) ligar();
        return;
    }

    bool botao = evt == EVT_BT1_CLIQUE || evt == EVT_BT1_LONGO ||
                 evt == EVT_BT2_CLIQUE || evt == EVT_BT2_LONGO;

    if (m.estado == EST_DESLIGADA) {
        if (botao || evt == EVT_CMD_ACORDAR) {
            aviso("Ligue a chave DIP");
            cafeteira_tocar(SOM_ERRO);
        }
        return;
    }
    if (m.estado == EST_ECO) {
        if (botao || evt == EVT_CMD_ACORDAR) ligar();   // qualquer botão acorda
        return;
    }
    if (m.estado == EST_CAFE_PRONTO) {
        mudar_estado(EST_PRONTA);   // qualquer toque fecha a comemoração...
        if (evt == EVT_BT1_CLIQUE || evt == EVT_BT2_CLIQUE) {
            return;                 // ...e só isso, para não fazer outro café sem querer
        }
    }

    switch (evt) {
    case EVT_CMD_DORMIR:
        desligar(EST_ECO, "comando UART");
        break;

    case EVT_BT1_CLIQUE:
        switch (m.estado) {
        case EST_PREPARANDO: cancelar_preparo(); break;
        case EST_MANUTENCAO:
            m.item_repor = (m.item_repor == REPOR_AGUA) ? REPOR_CAPSULAS : REPOR_AGUA;
            escolher_reposicao(false);
            cafeteira_tocar(SOM_CLIQUE);
            break;
        default:             proxima_pagina(); break;   // aquecendo, pronta, erro
        }
        break;

    case EVT_BT1_LONGO:
        switch (m.estado) {
        case EST_AQUECENDO:
        case EST_PRONTA:
        case EST_ERRO:       entrar_manutencao(); break;
        case EST_MANUTENCAO: sair_manutencao(); break;
        case EST_PREPARANDO: aviso("BT1 curto cancela"); break;
        default: break;
        }
        break;

    case EVT_CMD_CANCELAR:
        if (m.estado == EST_PREPARANDO) cancelar_preparo();
        break;

    case EVT_BT2_CLIQUE:
    case EVT_BT2_LONGO:
    case EVT_CMD_PREPARAR: {
        bool duplo = evt == EVT_BT2_LONGO;
        switch (m.estado) {
        case EST_AQUECENDO:  alternar_fila(duplo); break;   // água fria não extrai: espera na fila
        case EST_PRONTA:
        case EST_ERRO:       iniciar_preparo(duplo); break;
        case EST_MANUTENCAO: if (evt == EVT_BT2_CLIQUE) reabastecer(); break;
        default: break;
        }
        break;
    }

    default:
        break;
    }
}

// ---------------- atualização periódica ----------------

static void atualizar_periodico(float dt_s){
    int64_t agora = agora_ms();

    // Potenciômetro escolhe a receita (com café na fila, o pedido fica travado)
    bool escolhe_cafe = m.estado == EST_PRONTA || m.estado == EST_ERRO ||
                        (m.estado == EST_AQUECENDO && !m.cafe_na_fila);
    if (escolhe_cafe) {
        int nova = pot_zona(RECEITA_QTD, zona_cafe);
        if (nova != zona_cafe) {
            zona_cafe = nova;
            m.cafe = (tipo_cafe_t)nova;
            ultima_atividade_ms = agora;
            printf("[CAFE] %s: %d mL a %.1f mL/s\n", cafe_nome(m.cafe),
                   cafe_volume_ml(m.cafe), cafe_vazao_ml_s(m.cafe));
        }
    }
    if (m.estado == EST_MANUTENCAO) {
        int antes = zona_repo;
        escolher_reposicao(true);
        if (antes != zona_repo) ultima_atividade_ms = agora;
    }

    // Página de informação volta sozinha para a principal
    if (m.pagina != PAG_PRINCIPAL && agora >= pagina_ate_ms) {
        m.pagina = PAG_PRINCIPAL;
    }

    switch (m.estado) {
    case EST_AQUECENDO:
        if (m.temp_bloco_c >= TEMP_ALVO_C - 0.3f) {
            mudar_estado(EST_PRONTA);
            ultima_atividade_ms = agora;
            printf("[PRONTA] Bloco a %.1f C.\n", m.temp_bloco_c);
            if (m.cafe_na_fila) {
                m.cafe_na_fila = false;
                iniciar_preparo(m.duplo);
            } else {
                cafeteira_tocar(SOM_PRONTA);
            }
        }
        break;
    case EST_PREPARANDO:
        atualizar_preparo(dt_s);
        break;
    case EST_CAFE_PRONTO:
        if (agora >= cafe_pronto_ate_ms) mudar_estado(EST_PRONTA);
        break;
    case EST_ERRO:
        m.motivos_erro = motivos_falta(m.duplo);
        if (m.motivos_erro == 0) {
            aviso("Tudo certo! BT2");
            mudar_estado(EST_PRONTA);
        }
        break;
    default:
        break;
    }

    // Inatividade: aquecendo ou preparando ela está trabalhando
    bool ociosa = m.estado == EST_PRONTA || m.estado == EST_ERRO ||
                  m.estado == EST_MANUTENCAO || m.estado == EST_CAFE_PRONTO;
    if (ociosa) {
        int64_t restante = TIMEOUT_INATIVO_MS - (agora - ultima_atividade_ms);
        m.inativo_restante_s = (int)(restante / 1000);
        if (restante <= 0) desligar(EST_ECO, "90 s sem uso");
    } else {
        ultima_atividade_ms = agora;
        m.inativo_restante_s = TIMEOUT_INATIVO_MS / 1000;
    }
}

// Lê o que as outras tasks produziram e publica o que a máquina decidiu
static void ler_entradas(void){
    cafeteira_bloquear();
    cafeteira_t *c = cafeteira();
    m.pot_bruto       = c->pot_bruto;
    m.pot_pct         = c->pot_pct;
    m.temp_bloco_c    = c->temp_bloco_c;
    m.dht_valido      = c->dht_valido;
    m.chave_geral     = c->chave_geral;
    cafeteira_liberar();
}

static void publicar(void){
    m.agua_ml       = estoque.agua_ml;
    m.capsulas      = estoque.capsulas;
    m.total_cafes   = estoque.total_cafes;
    m.total_agua_ml = estoque.total_agua_ml;
    if (falha_nvs) m.motivos_erro |= FALHA_NVS;

    cafeteira_bloquear();
    cafeteira_t *c = cafeteira();
    c->estado             = m.estado;
    c->cafe               = m.cafe;
    c->duplo              = m.duplo;
    c->pagina             = m.pagina;
    c->cafe_na_fila       = m.cafe_na_fila;
    c->motivos_erro       = m.motivos_erro;
    c->agua_ml            = m.agua_ml;
    c->capsulas           = m.capsulas;
    c->total_cafes        = m.total_cafes;
    c->total_agua_ml      = m.total_agua_ml;
    c->fase               = m.fase;
    c->volume_alvo_ml     = m.volume_alvo_ml;
    c->volume_ml          = m.volume_ml;
    c->vazao_ml_s         = m.vazao_ml_s;
    c->vazao_alvo_ml_s    = m.vazao_alvo_ml_s;
    c->vazao_pelo_pot     = m.vazao_pelo_pot;
    c->pressao_bar        = m.pressao_bar;
    c->preparo_restante_s = m.preparo_restante_s;
    c->item_repor         = m.item_repor;
    c->opcao_repor        = m.opcao_repor;
    c->inativo_restante_s = m.inativo_restante_s;
    c->ligada_desde_ms    = m.ligada_desde_ms;
    c->aquecimento_pedido = m.aquecimento_pedido;
    c->bomba_duty_alvo    = m.bomba_duty_alvo;
    memcpy(c->aviso, m.aviso, sizeof(m.aviso));
    c->aviso_ate_ms       = m.aviso_ate_ms;
    cafeteira_liberar();
}

void task_maquina(void *pvParameters){
    cafeteira_copiar(&m);

    esp_err_t erro = estoque_iniciar(&estoque);
    if (erro != ESP_OK) {
        falha_nvs = true;
        estoque = (estoque_t){0};
        printf("[ERRO] NVS indisponivel: %s\n", esp_err_to_name(erro));
    } else if (estoque.preparando) {
        printf("[RECUPERACAO] A placa reiniciou no meio de um cafe: cafe descartado.\n");
        estoque_t recuperado = estoque;
        recuperado.preparando = false;
        confirmar_estoque(recuperado);
    }
    mostrar_estoque();

    // Espera a 1ª leitura do DHT11 (até 5 s) antes de aceitar o "liga": assim o
    // aquecimento já parte da temperatura ambiente medida, e não de um valor padrão.
    for (int i = 0; i < 50; i++) {
        cafeteira_bloquear();
        bool pronto = cafeteira()->dht_valido;
        cafeteira_liberar();
        if (pronto) break;
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    vTaskDelay(pdMS_TO_TICKS(150));   // dá tempo da task_aquecedor copiar o ambiente

    ultima_atividade_ms = agora_ms();
    publicar();

    int64_t ultimo_ciclo = agora_ms();
    while (1) {
        evento_t evento;
        bool chegou = xQueueReceive(xFilaEventos, &evento, pdMS_TO_TICKS(PERIODO_MAQUINA_MS)) == pdTRUE;

        ler_entradas();
        if (chegou) {
            tratar_evento(evento.tipo);
        }
        int64_t agora = agora_ms();
        if (agora - ultimo_ciclo >= PERIODO_MAQUINA_MS || chegou) {
            atualizar_periodico((agora - ultimo_ciclo) / 1000.0f);
            ultimo_ciclo = agora;
        }
        estado_maquina_t antes;
        cafeteira_bloquear();
        antes = cafeteira()->estado;
        cafeteira_liberar();
        publicar();
        if (chegou || antes != m.estado) {
            cafeteira_redesenhar();   // acorda a task_oled na hora (semáforo binário)
        }
    }
}
