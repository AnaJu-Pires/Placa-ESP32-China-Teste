# Plano de teste dos periféricos – placa GRUSEMB (projeto do Gabriel)

> Este plano é do **firmware de teste** (branch `firmware-teste-perifericos`). Nesta branch o
> firmware é a cafeteira com FreeRTOS: veja `EXPLICACAO_PROJETO.md`.

Firmware em ESP-IDF v5.5.x + FreeRTOS para o ESP32 DevKit de 38 pinos.
Cada periférico tem **um driver** em `components/` (GPIO configurado por `gpio_config_t`)
e **uma task** em `main/tasks/`. As tasks trocam informação por um estado compartilhado
protegido por mutex (`main/estado_placa.c`) e o buzzer recebe pedidos por uma fila.

## Como compilar e gravar

```bash
idf.py set-target esp32     # só na primeira vez
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

O terminal mostra um painel com o estado de tudo a cada 1 s e o OLED mostra o mesmo painel.

## Mapa de pinos usado (tirado do `GRUSEMB_Projeto_PCB.kicad_pcb`)

| Periférico | Componente | GPIO | Observação |
|---|---|---|---|
| LED 1 / 2 / 3 | D2 / D3 / D4 (R3–R5 220 Ω) | 26 / 27 / 14 | acendem em nível alto |
| Buzzer | BZ1 via Q2 (BC337) | 13 | buzzer **ativo** 5 V |
| Relé | K1 via U6 (PC817) + Q3 | 19 | nível alto energiza a bobina |
| PWM de potência | Q1 (MOSFET) via U1 (PC817), borne J5 | 32 | 200 Hz, não invertido |
| Botão 1 / Botão 2 | SW1 / SW2 (pull-up 10 k) | 23 / 18 | apertado = 0 |
| Chave DIP | SW3 (pull-up 10 k) | 4 | ON = 0 |
| Potenciômetro | RV1 | 34 (ADC1_CH6) | 0–3,3 V |
| DHT11 | U2 (pull-up 4k7) | 25 | |
| I2C SDA / SCL | OLED U3 + J2 + J3 (pull-up 4k7) | 21 / 22 | OLED em 0x3C |
| UART externa | J4 (pino 3 = TX, pino 4 = RX) | 17 / 16 | UART2, 115200 8N1 |

Se algum pino mudar, altere só `components/placa_pinos/include/placa_pinos.h`.

## O que cada task valida e como observar

| # | Task (prioridade, período) | Valida | Como testar | Resultado esperado (PASSOU) |
|---|---|---|---|---|
| 1 | `task_leds` (2, 50 ms) | D2–D4, R3–R5, GPIO 26/27/14 | Só observar ao ligar. Depois girar o potenciômetro. | Autoteste: LED1, LED2, LED3 sozinhos e depois os 3 juntos. Depois, barra: 1 LED no início do curso, 2 no meio, 3 no fim. |
| 2 | `task_buzzer` (2, aperiódica/fila) | BZ1, Q2, R6, GPIO 13 | Ouvir ao ligar; apertar botões; mudar a chave. | 2 bipes ao ligar; 1 bipe curto por botão; 2 bipes curtos ao mudar a chave DIP. |
| 3 | `task_botoes` (3, 20 ms) | SW1, SW2, SW3, pull-ups R14–R16 | Apertar BT1 e BT2 algumas vezes; mudar a chave DIP. | Contadores BT1/BT2 sobem **uma vez por aperto** (sem repique); `*` aparece no OLED enquanto apertado; DIP mostra ON/OFF. |
| 4 | `task_potenciometro` (3, 100 ms) | RV1, ADC1, 3,3 V | Girar de um extremo ao outro. | Valor bruto vai de ~0 a 4095 e a tensão de ~0 a ~3100 mV, sem saltos. Confira a tensão com multímetro no cursor do RV1. |
| 5 | `task_dht11` (3, 2 s) | U2, R1, GPIO 25 | Esperar 10 s; depois soprar/segurar o sensor. | Temperatura ambiente plausível (20–35 °C) e umidade 20–90 %. Ao soprar, a umidade sobe. Contador `e:` (falhas) fica em 0 ou quase. |
| 6 | `task_rele` (2, 50 ms) | U6, Q3, D6, K1 | Apertar BT1 (liga/desliga). Multímetro em continuidade entre os bornes do J6. | “Clique” do relé e continuidade mudando entre os pinos do J6. Ver alerta do relé abaixo. |
| 7 | `task_carga_pwm` (2, 50 ms) | U1, Q1, D1, J5, fusível F2 | Ligar uma carga 12 V no J5 (lâmpada, fita de LED ou motor DC). Chave DIP em ON e girar o potenciômetro. | Brilho/velocidade acompanha o potenciômetro (0 a 100 %). Com DIP em OFF a carga apaga. Sem carga: multímetro DC no J5 (pinos 1 e 3) mostra tensão média proporcional. |
| 8 | `task_uart_ext` (1, 1 s) | J4, GPIO 17/16 | **(a)** Jumper entre J4 pino 3 (TX) e pino 4 (RX). **(b)** Ou conversor USB-serial no J4 (115200). | (a) `UART: n/n OK` (tudo que sai volta). (b) O PC recebe `PING 0`, `PING 1`…; o que for digitado no PC aparece no monitor como “Recebido no J4”. |
| 9 | `task_oled` (1, 250 ms) | U3, I2C, R2/R13, J2/J3 | Observar o display; opcional: ligar outro módulo I2C em J2/J3. | Varredura I2C mostra `0x3C` no terminal; o painel de 8 linhas aparece e atualiza. Um módulo em J2/J3 aparece como endereço extra na linha `I2C:`. |
| 10 | `task_serial` (1, 1 s) | Console USB | `idf.py monitor` | Painel “ESTADO DA PLACA” a cada segundo com todos os itens acima. |

A ordem das prioridades segue o slide da aula: aquisição e entradas (3) > atuadores (2) > comunicação e exibição (1).

## Painel do OLED (128x64)

```
TESTE PLACA t=123s       tempo desde o boot
POT 2048 1585mV  50%     valor bruto, tensão e posição
DHT 25C 60% e:0          temperatura, umidade, falhas
BT1 *3   BT2  1          * = apertado agora, número = apertos
RELE:LIG PWM: 50%        estado do relé e duty da carga
LED:BARRA DIP:ON         modo dos LEDs (BT2) e chave DIP
UART:12/12 OK            ecos recebidos / enviados no J4
I2C:3C                   endereços achados na varredura
```

Se o display for o de 0,91" (128x32), troque `OLED_ALTURA` para 32 em
`components/oled/include/oled.h`: o painel passa a alternar entre duas páginas de 4 linhas.

## Alertas de hardware para a validação

- **Relé K1:** no footprint o +12 V cai no pino 5, que no relé SRD/J107F é o COMUM (já apontado na
  revisão do projeto). Se o relé não clicar, confira primeiro se o LED do U6 e o Q3 estão sendo
  acionados (com BT1 ligado, o coletor do Q3 deve ir para ~0 V). Se sim, o firmware está certo e o
  problema é a pinagem do relé.
- **J5 (carga):** pino 2 = entrada +V da carga (passa pelo F2), pino 1 = + da carga, pino 3 = – da carga
  (dreno do MOSFET), pino 4 = GND. Comece com uma carga pequena.
- **PWM em 200 Hz:** o PC817 é lento para desligar; frequência alta deixaria o MOSFET esquentando.
  Para mudar, altere `CARGA_PWM_FREQ_HZ` em `components/carga_pwm/include/carga_pwm.h`.
- **DHT11:** precisa de ~1,5 s após ligar; a primeira leitura sai depois disso.
