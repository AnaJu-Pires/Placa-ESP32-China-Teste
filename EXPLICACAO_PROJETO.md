# Cafeteira de cápsula com FreeRTOS na placa GRUSEMB

Etapa 2 de Sistemas Embarcados: aplicação com RTOS rodando na placa fabricada.

O firmware transforma a placa numa cafeteira de cápsula (inspirada na Nespresso). Ele aquece o
"thermoblock", pressuriza a cápsula, extrai o café com vazão em mL/s, desconta água e cápsulas
de um estoque salvo na flash e mostra tudo no OLED com desenhos e animações. A base é o projeto
`cafeteira-esp32-adaptada`, reescrito em FreeRTOS com uma task por periférico e usando **todos**
os periféricos da placa.

- **Plataforma:** ESP32 DevKit 38 pinos (ESP32-WROOM-32), ESP-IDF v5.5.6, FreeRTOS
- **Branch:** `firmware-cafeteira-rtos` (o firmware de teste continua em `firmware-teste-perifericos`)
- **Telas do OLED:** `docs/telas_oled.png` (geradas a partir do próprio código de desenho)

---

## 1. A placa: o que tem e para que a cafeteira usa

| Bloco da placa | Componentes | GPIO | Papel na cafeteira |
|---|---|---|---|
| 3 LEDs: vermelho, verde e azul | D2, D3, D4 com R3–R5 (220 Ω) | 26, 27, 14 | Vermelho = calor/alerta, verde = pronta, azul = água em movimento |
| Buzzer ativo 5 V | BZ1 acionado por Q2 (BC337) via R6 | 13 | Sons: ligar, pronta, café pronto, erro, cancelar |
| Relé 12 V | K1, optoacoplador U6 (PC817), Q3, diodo D6 | 19 | **Resistência do aquecedor** (termostato liga/desliga) |
| Saída PWM de potência | U1 (PC817) + MOSFET Q1, borne J5, fusível F2 | 32 | **Bomba d'água**: duty proporcional à vazão em mL/s |
| Botão 1 | SW1 com pull-up R14 (10 kΩ) | 23 | Navega pelas páginas do OLED, cancela o café, 3 s abre a manutenção |
| Botão 2 | SW2 com pull-up R15 (10 kΩ) | 18 | Faz a receita, põe na fila, confirma reposição; 1,5 s faz a receita dupla |
| Chave DIP | SW3 com pull-up R16 (10 kΩ) | 4 | **Liga/desliga** da cafeteira: OFF corta tudo na hora, ON liga |
| Potenciômetro | RV1, no ADC1 canal 6 | 34 | Escolhe a receita; durante o café ajusta a vazão |
| Sensor DHT11 | U2 com pull-up R1 (4k7) | 25 | Temperatura ambiente = temperatura inicial da água |
| Display OLED 0,96" | U3 SSD1306 128x64, endereço 0x3C | SDA 21 / SCL 22 | Telas, carinhas, xícara animada, informações |
| Conectores I2C extras | J2 e J3 (pull-ups R2 e R13, 4k7) | 21 / 22 | Mesmo barramento do OLED (aparecem na varredura) |
| UART externa | J4 (TX pino 3, RX pino 4) | 17 / 16 | Telemetria CSV e comandos de texto (115200 8N1) |

**Detalhes de hardware que valem citar:**

- **Isolação por optoacoplador:** o relé e o MOSFET ficam do lado de 12–18 V. O ESP32 só acende o
  LED interno do PC817, então um surto na carga não volta para o microcontrolador.
- **Diodo de roda livre (D6) no relé:** a bobina é indutiva. Quando o transistor corta, o diodo
  absorve o pico de tensão.
- **PWM a 200 Hz:** o PC817 é lento para desligar (dezenas de µs). Frequência baixa evita que o
  MOSFET fique muito tempo na região linear e esquente.
- **Entradas com pull-up de 10 kΩ:** botão apertado ou chave em ON leva o pino a 0 V. O firmware
  também liga o pull-up interno, por segurança.
- **GPIO34 só entrada:** é um pino exclusivo de ADC, ideal para o potenciômetro.
- **Alimentação:** pelo USB só existe 3,3 V para a lógica, então LEDs, botões, POT, DHT11, OLED e
  UART funcionam. **Buzzer, relé e PWM só funcionam com a fonte de bancada (15–18 V).**

---

## 2. Arquitetura do firmware

```
components/              drivers (um por periférico, configuração por gpio_config_t / structs do IDF)
  placa_pinos/           mapa de pinos (único lugar onde os GPIOs aparecem)
  leds/ botoes/ buzzer/ rele/ carga_pwm/ potenciometro/ dht11/ oled/ uart_ext/
main/
  main.c                 cria os recursos do RTOS, configura os drivers e cria as tasks
  config_cafeteira.h     todos os números (receitas, vazões, temperaturas, tempos)
  cafeteira.c/.h         estado compartilhado + mutex, filas e semáforo
  estoque.c/.h           água, cápsulas e estatísticas na flash (NVS)
  tasks/task_*.c         uma task por periférico + a máquina de estados
  ui/desenhos.c          xícara, carinhas, termômetro, tanque, ícones
  ui/telas.c             uma função de desenho por tela
```

Os drivers em `components/` são os mesmos do firmware de teste que a Ana já validou na placa.
O driver do OLED ganhou primitivas gráficas: pixel, linha (Bresenham), círculo (ponto médio),
retângulo, bitmap e texto em escala 1, 2 ou 3. A fonte também ganhou o símbolo de grau.

### 2.1 As 10 tasks

| Task | Prioridade | Período | O que faz |
|---|---|---|---|
| `task_botoes` | 4 | 10 ms | Debounce de BT1, BT2 e chave DIP; detecta clique curto e pressão longa; manda eventos para a fila |
| `task_maquina` | 3 | evento ou 50 ms | Máquina de estados: decide tudo e escreve no estado compartilhado |
| `task_potenciometro` | 3 | 50 ms | Média de 16 leituras do ADC, sem a maior e a menor |
| `task_dht11` | 3 | 2 s | Lê temperatura e umidade ambiente (protocolo de 1 fio por software) |
| `task_aquecedor` | 2 | 100 ms | Modelo térmico do bloco + termostato no relé K1 |
| `task_bomba` | 2 | 50 ms | Aplica o PWM da bomba no J5 com rampa (soft start) |
| `task_leds` | 2 | 50 ms | Padrões dos LEDs vermelho, verde e azul conforme o estado |
| `task_buzzer` | 2 | aperiódica | Bloqueada na fila de sons; toca o ritmo pedido |
| `task_uart_ext` | 1 | 100 ms / 1 s | Recebe comandos e envia telemetria pelo J4 |
| `task_oled` | 1 | 100 ms ou semáforo | Desenha a tela (cerca de 10 quadros por segundo) |

**Por que essas prioridades:** entrada do usuário (4) nunca pode ser perdida. O controle (3)
decide logo depois. Os atuadores (2) aplicam a decisão. A interface (1) é a mais demorada,
porque a transferência I2C de um quadro leva uns 25 ms, e pode esperar.

As tasks periódicas usam `vTaskDelayUntil`, que mantém o período exato sem acumular atraso.

### 2.2 Comunicação entre tasks (mecanismos do FreeRTOS)

| Mecanismo | Nome | De → para | Por quê |
|---|---|---|---|
| **Mutex** | `xMutexEstado` | todas | Protege a struct `cafeteira_t`. Cada campo tem **uma task dona** que escreve; as outras só leem |
| **Fila** | `xFilaEventos` (10) | botões, chave e UART → máquina | Nenhum clique se perde, mesmo se a máquina estiver ocupada. A máquina dorme na fila |
| **Fila** | `xFilaSons` (6) | qualquer task → buzzer | Quem pede o som não espera o som terminar |
| **Semáforo binário** | `xSemaforoTela` | máquina → OLED | Ao apertar um botão a tela atualiza na hora, sem esperar o próximo quadro |

A `task_oled` e a `task_leds` **copiam** o estado com o mutex (alguns microssegundos) e desenham
com a cópia. Assim o mutex nunca fica preso durante os ~25 ms do I2C.

A `task_maquina` nunca escreve em GPIO. Ela só decide, por exemplo "aquecimento ligado" ou
"bomba a 50 %". O relé, o PWM, os LEDs e o buzzer são aplicados pelas tasks de cada periférico.
Isso é o desacoplamento que o RTOS permite.

---

## 3. Máquina de estados

```
DESLIGADA --chave DIP ON--> AQUECENDO --chegou a 86 °C--> PRONTA --BT2--> PREPARANDO
PREPARANDO --terminou--> CAFE PRONTO --4 s--> PRONTA
PREPARANDO --BT1--> PRONTA (cancelado)
PRONTA --BT2 sem água ou cápsula--> ERRO --repôs--> PRONTA
AQUECENDO / PRONTA / ERRO --BT1 3 s--> MANUTENCAO --BT1 3 s--> PRONTA ou AQUECENDO
PRONTA / ERRO / MANUTENCAO --90 s parada--> ECONOMIA --qualquer botão--> AQUECENDO ou PRONTA
qualquer estado --chave DIP OFF--> DESLIGADA
```

**Por que a chave DIP liga e desliga, e não um botão:** a chave tem posição fixa, então dá para
ver de longe se a máquina está ligada, e ela corta a resistência e a bomba na hora, até no meio
do café, como a chave geral de um equipamento de verdade. Os botões ficaram livres para o uso
do dia a dia. O modo **economia** é a "soneca" depois de 90 s parada: desliga a resistência,
mas qualquer botão acorda a máquina (sem precisar mexer na chave).

**LEDs coloridos:** cada cor tem um significado fixo. **Vermelho** é calor ou alerta (resistência
ligada ou erro), **verde** é pronta/ok e **azul** é água em movimento (café saindo, fila,
reposição de água). Se a ordem das cores na sua placa for outra, troque `LED_VERMELHO`,
`LED_VERDE` e `LED_AZUL` em `main/config_cafeteira.h`.

| Estado | LEDs | OLED |
|---|---|---|
| Desligada (chave OFF) | Todos apagados | Carinha dormindo com "Zzz" e "Chave DIP: ligar" |
| Economia | Verde dá uma piscadinha a cada 3 s | Carinha dormindo, "Aperte um botão", bloco esfriando |
| Aquecendo | Vermelho pisca devagar; azul fixo se tem café na fila | Termômetro enchendo, temperatura grande, barra, tempo restante, temperatura inicial (DHT11), carinha concentrada suando |
| Pronta | Verde fixo; vermelho acende junto quando o termostato liga o relé | Carinha feliz que pisca, receita, volume, vazão, xícara com fumaça, seletor das 4 receitas, água e cápsulas |
| Preparando | Azul pisca no ritmo da água (mais mL/s, pisca mais rápido); vermelho = relé | "Preparando a cápsula" nos primeiros 5 s; depois gotas caindo e a xícara enchendo, mL, mL/s e tempo restante. "x2" no título se for duplo |
| Café pronto | Vermelho → verde → azul girando | Carinha sorrindo e com olhos de coração, corações subindo da xícara, número do café |
| Erro | Vermelho fixo | Carinha triste chorando e o motivo (falta água, falta cápsula ou falha na flash) |
| Manutenção | Azul (água) ou verde (cápsulas) piscando | Tanque com ondinha ou cápsulas, quantidade escolhida no POT |

Páginas de informação (BT1 curto passa para a próxima, nos estados aquecendo, pronta e erro;
voltam sozinhas para a tela principal depois de 20 s): **Controles** (cola dos botões),
**Estoque** (quantas vezes ainda dá para fazer a receita escolhida), **Sensores** (DHT11,
bloco, resistência, bomba, POT, chave), **Números** (cafés feitos, água usada, tempo ligada,
tempo até a economia) e **FreeRTOS** (tasks rodando, memória livre, tempo ligada).

**Regra das telas:** só aparece o que vem de um sensor, do estado real da máquina ou que ajuda
quem está usando. Nada de número inventado: a placa não tem sensor de pressão, então a tela não
mostra pressão.

### Receitas (potenciômetro)

| Receita | Volume | Vazão | Cápsulas | Duplo (BT2 1,5 s) |
|---|---|---|---|---|
| Ristretto | 25 mL | 1,5 mL/s | 1 | 50 mL, 2 cápsulas |
| Espresso | 40 mL | 2,0 mL/s | 1 | 80 mL, 2 cápsulas |
| Lungo | 110 mL | 2,5 mL/s | 1 | 220 mL, 2 cápsulas |
| Água quente (chá) | 150 mL | 3,0 mL/s | 0 (não pressuriza) | 300 mL |

O POT é dividido em 4 faixas com **histerese**: para trocar de receita é preciso passar um
pouco do limite da faixa, então o ruído do ADC não fica trocando a seleção sozinho.

---

## 4. O que melhorou em relação ao projeto original

| Antes (`cafeteira-esp32-adaptada`) | Agora |
|---|---|
| Um loop único em `app_main` a cada 20 ms | 10 tasks FreeRTOS, mutex, 2 filas e semáforo binário |
| Temperatura só pelo tempo, ambiente fixo em 25 °C | Modelo térmico com o **DHT11**: o bloco parte da temperatura ambiente medida e esfria até ela |
| Aquecimento só simulado | **Relé K1** como resistência real, com termostato e histerese (84–86 °C) |
| Vazão fixa de 2 mL/s | Vazão em **mL/s** por receita (1,5 / 2,0 / 2,5), com rampa, ajustável no POT durante o preparo, aplicada como **PWM** no J5 |
| 2 receitas (curto e longo) | 4 receitas (ristretto, espresso, lungo e água quente para chá) e receita dupla |
| Informação só no monitor serial | OLED com 7 telas animadas e 4 páginas de informação |
| BT1 liga/desliga | **Chave DIP** liga/desliga (OFF corta tudo na hora); BT1 virou navegação e cancelar; modo economia acorda com qualquer botão |
| LEDs só de estado | LEDs por **cor** com significado fixo (vermelho = calor, verde = pronta, azul = água) |
| Buzzer passivo com notas | Buzzer ativo com ritmos diferentes por evento, numa task própria |
| Sem comunicação externa | Telemetria CSV e comandos pela UART do J4 |
| Só estoque na flash | Estoque e estatísticas (cafés feitos, água usada) na NVS |
| Botões lidos no loop com espera | Debounce por tempo, sem `vTaskDelay` no meio (nenhum clique se perde) |

Mantido do original: estoque na NVS gravado a cada 10 mL, recuperação se a placa reiniciar no
meio do café, fila de café durante o aquecimento, religar quente sem esperar e desligamento por
inatividade.

---

## 5. Detalhes técnicos que o professor pode perguntar

### 5.1 Temperatura: como o DHT11 entra

A placa não tem sensor na água, então a temperatura do bloco é calculada na `task_aquecedor` a
cada 100 ms (método de Euler, passo de 0,1 s):

```
dT/dt = 2,8·relé  −  0,004·(T − T_ambiente)  −  0,6·vazão
        resistência   perda para o ambiente     água fria passando
```

- **T_ambiente vem do DHT11.** Quando a placa liga, o bloco começa na temperatura ambiente
  medida. É a "temperatura inicial da água" no modo aquecendo, e aparece na tela como
  "agua ini 24°C DHT11".
- A `task_maquina` espera a primeira leitura do DHT11 (até 5 s) antes de aceitar o "liga".
- Num dia frio o aquecimento demora mais, e num dia quente demora menos. De 24 °C até 86 °C leva
  cerca de 23 s, igual à Essenza Mini.
- Desligada, o bloco esfria pela lei de Newton até o ambiente. Religar logo depois aquece mais
  rápido.
- Se o DHT11 falhar, usa 25 °C e a página de sensores mostra o número de falhas.

### 5.2 Termostato no relé

- Esquentando: relé ligado direto até 86 °C.
- Depois, **histerese**: desliga em 86 °C e só religa abaixo de 84 °C. Sem histerese o relé
  ficaria ligando e desligando sem parar perto do alvo, o que gasta o contato.
- Durante o café a água fria derruba a temperatura, e o relé liga para compensar. Dá para ouvir o
  clique e ver a chama no topo do OLED.

### 5.3 Vazão em mL/s e a bomba (PWM)

- Cada receita tem uma vazão nominal: ristretto 1,5, espresso 2,0 e lungo 2,5 mL/s.
- O volume é a **integral da vazão no tempo**: `volume += vazão × dt`, a cada 50 ms.
- A vazão real sobe e desce em rampa (2 mL/s²), como a inércia de uma bomba.
- **POT durante o preparo:** se o potenciômetro for girado mais de 10 %, ele assume a vazão
  (0,5 a 4,0 mL/s) e o OLED mostra "POT". A margem de 10 % evita que o ruído do ADC mexa na
  vazão sozinho.
- O PWM no J5 é proporcional: 4,0 mL/s = 100 %, 2,0 mL/s = 50 %. A `task_bomba` ainda faz uma
  rampa de 5 % a cada 50 ms (soft start).
- Antes da primeira gota há 5 s de pré-infusão (a bomba enche o circuito a 60 %). O OLED só
  mostra "Preparando a cápsula..." e o tempo restante.

### 5.4 Flash (NVS)

- Água, cápsulas, "preparo em andamento" e estatísticas ficam em **um único registro** (blob) com
  número de versão.
- O estoque da RAM só muda **depois** que a gravação deu certo. Se a flash falhar, a máquina
  trava em erro, porque não dá para garantir o estoque.
- Durante o café grava a cada 10 mL, para poupar a flash. Se a placa reiniciar no meio do café, a
  conta da água erra menos de 10 mL e o café é descartado.

### 5.5 Botões sem perder clique

O firmware de teste usava `vTaskDelay` dentro do debounce. Agora o debounce é **por tempo**: a
leitura precisa ficar estável por 40 ms. A task nunca dorme no meio, então dá para medir pressão
longa (BT1 3 s, BT2 1,5 s) e nenhum aperto se perde.

O botão longo é detectado **enquanto ainda está apertado** (a máquina avisa com um bipe assim que
completa o tempo), e aí soltar não gera um clique curto. Por isso BT2 curto e BT2 longo nunca se
confundem.

### 5.6 OLED

- **Todas as telas seguem o mesmo gabarito** (definido no topo de `main/ui/telas.c`):

  ```
  y  0..8   barra do topo: título à esquerda, chama + temperatura do bloco à direita
  y 11..52  conteúdo: carinha sempre com raio 12 na coluna da esquerda, texto a partir de x=32
  y 56..63  rodapé: dica dos botões da tela
  ```

  Os avisos rápidos ("Café na fila!", "+200 mL de água"...) aparecem **no rodapé, no lugar da
  dica**, em letras invertidas. Assim nunca cobrem a informação da tela.
- As páginas de informação têm o número da página no canto (ex.: "3/6") e no máximo 5 linhas de
  texto, com o mesmo espaçamento.
- Buffer de 1 KB na RAM (128x64 pixels, 1 bit cada). Só a `task_oled` mexe nele.
- Todos os desenhos são feitos com primitivas: círculo pelo algoritmo do ponto médio, linha por
  Bresenham, arcos com seno e cosseno (boca das carinhas) e bitmaps pequenos (gota,
  cápsula, chama, coração).
- As animações usam o contador de quadros: fumaça com uma onda de 8 passos, gotas caindo na
  velocidade da vazão, carinha piscando, "Zzz" subindo, lágrima escorrendo, corações.

### 5.7 UART no J4

- A cada 1 s envia uma linha CSV:
  `t_ms;estado;cafe;duplo;bloco_C;amb_C;umid;rele;vol_mL;alvo_mL;vazao_mL_s;pwm;agua_mL;caps`.
  Dá para abrir num conversor USB-serial e plotar a curva de aquecimento no PC.
- Aceita os comandos `LIGA` (acorda do modo economia), `DESLIGA` (vai para o modo economia),
  `CAFE`, `DUPLO`, `CANCELA` e `STATUS`. Eles viram eventos na mesma fila dos botões: a máquina
  não sabe se o pedido veio do botão ou da serial.
- Por segurança, a serial **não** liga a máquina com a chave DIP em OFF: só a chave liga de verdade.

---

## 6. Como usar

| Controle | Função |
|---|---|
| **Chave DIP** | Liga e desliga a cafeteira. OFF desliga tudo na hora (cancela o café e só desconta a água já usada) |
| **POT** | Escolhe a receita: ristretto, espresso, lungo ou água quente. Durante o preparo, ajusta a vazão em mL/s. Na manutenção, a quantidade |
| **BT2 curto** | Faz a receita. Aquecendo, põe na fila (ou tira). Na manutenção, confirma a reposição |
| **BT2 por 1,5 s** | Receita **dupla** (dobro de água e de cápsulas) |
| **BT1 curto** | Passa as páginas de informação. Durante o café, cancela. Na manutenção, troca entre água e cápsulas |
| **BT1 por 3 s** | Entra ou sai da manutenção (repor água e cápsulas) |
| **Qualquer botão** | Acorda do modo economia |

Depois de 90 s parada ela entra no modo economia (menos enquanto aquece ou prepara). O OLED
mostra a contagem nos últimos 30 s. A página **Controles** do OLED tem essa tabela resumida.

## 6.1 Passo a passo: do USB ao café pronto

**0. Antes de ligar:** deixe a chave DIP em **OFF**. Só com USB, a lógica funciona (OLED, LEDs,
botões, POT, DHT11, UART). **Buzzer, relé e bomba (PWM no J5) só respondem com a fonte de
bancada de 15–18 V.** Sem ela, o firmware segue igual: a temperatura continua subindo na tela
(é calculada), só não há clique do relé, bipe nem carga no J5.

**1. Gravou e a placa reiniciou (0 a 3 s)**
- Monitor serial: o banner com os controles e "Configurando ...: OK" para cada periférico.
- LEDs: autoteste vermelho, verde e azul (0,2 s cada).
- OLED: abertura com a xícara enchendo e "CAFETEIRA" (2,5 s).
- DHT11: primeira leitura cerca de 1,2 s depois de ligar. O serial mostra "Ambiente: 24 C, 61 % UR".

**2. Tela DESLIGADA (chave DIP em OFF)**
- OLED: carinha dormindo com "Zzz", temperatura e umidade do ambiente, rodapé "Chave DIP: ligar".
- LEDs: todos apagados.
- BT1 ou BT2 aqui: o rodapé mostra "Ligue a chave DIP" e nada liga.

**3. Chave DIP em ON: AQUECENDO (cerca de 23 s a partir de 24 °C)**
- O bloco parte da temperatura do DHT11 e sobe até 86 °C. O rodapé mostra "Água inicial 24°C DHT".
- OLED: termômetro enchendo, temperatura grande, barra de progresso, "faltam Xs" e carinha concentrada suando. A chama no topo indica a resistência ligada.
- LEDs: vermelho piscando devagar. Com a fonte: relé ligado direto e 3 bipes.
- POT: já escolhe a receita (aparece no topo da próxima tela).
- BT2: põe o café na fila (LED azul acende, rodapé "Café na fila!"). Apertando de novo, tira.
- BT2 segurado 1,5 s: põe a receita dupla na fila.
- BT1: passa as páginas de informação. BT1 segurado 3 s: manutenção.

**4. PRONTA (chegou a 86 °C)**
- Se havia café na fila, ele começa sozinho. Senão: 2 bipes e a tela de pronta.
- OLED: carinha feliz, nome da receita, volume grande, vazão em mL/s, xícara com fumaça, água e cápsulas no estoque, e o seletor de 4 quadradinhos mostrando a posição do POT.
- LEDs: verde fixo. O vermelho acende junto quando o termostato religa a resistência (a cada ~8 s, quando o bloco cai abaixo de 84 °C).
- **POT:** de um extremo ao outro, Ristretto 25 mL → Espresso 40 mL → Lungo 110 mL → Água quente 150 mL.
- **BT2:** faz a receita. **BT2 segurado 1,5 s:** faz a dupla (dobro de água e 2 cápsulas).
- **BT1:** páginas Controles → Estoque → Sensores → Números → FreeRTOS → volta. Elas voltam sozinhas depois de 20 s.

**5. PREPARANDO (exemplo: espresso de 40 mL)**
- 0 a 5 s: "Preparando a cápsula..." com pontinhos animados. A cápsula já foi descontada. A bomba roda a 60 %.
- 5 a ~25 s: gotas caindo, xícara enchendo, volume em mL, vazão em mL/s, barra e "faltam Xs". LED azul pisca no ritmo da água.
- **POT:** girando mais de 10 %, ele assume a vazão (0,5 a 4,0 mL/s). Aparece "POT" ao lado da vazão e o tempo restante muda.
- **BT1:** cancela. Só a água que já saiu é descontada.
- **Chave DIP em OFF:** desliga tudo na hora, também descontando só a água usada.
- Serial: uma linha a cada 10 mL ("[EXTRACAO] 10/40 mL | 2.0 mL/s | ...").

**6. CAFÉ PRONTO (4 s)**
- OLED: carinha sorrindo e depois com olhos de coração, corações subindo, "#8 café". Com a fonte, 4 bipes.
- LEDs: vermelho → verde → azul girando.
- Qualquer botão fecha a tela antes dos 4 s. Depois volta para PRONTA.

**7. Faltou água ou cápsula: ERRO**
- Ao apertar BT2 sem o suficiente: carinha triste e o que faltou ("- água 20/40mL", "- cápsulas 0/1"). LED vermelho fixo.
- Se o POT for para uma receita que cabe no estoque, volta sozinha para PRONTA ("Tudo certo! BT2").
- Para repor: **BT1 segurado 3 s**.

**8. MANUTENÇÃO (repor)**
- Começa em água: tanque com o nível, "+200 mL" grande. LED azul piscando.
- **POT** escolhe quanto repor (água de 200 em 200 mL até encher; cápsulas de 1 até completar 5).
- **BT2** confirma (rodapé "+200 mL de água"). **BT1** troca para cápsulas (LED verde piscando).
- **BT1 segurado 3 s** sai. Se o bloco esfriou, volta para AQUECENDO.

**9. Ficou parada 90 s: ECONOMIA**
- Nos últimos 30 s, a tela de pronta mostra "Economia em Xs" no rodapé.
- Desliga a resistência e mostra a carinha dormindo com "Aperte um botão". O verde dá uma piscadinha a cada 3 s.
- Qualquer botão acorda. Se o bloco ainda está acima de 84 °C, volta direto para PRONTA. Senão, aquece só o que falta.

**10. Reiniciou a placa**
- Estoque e número de cafés continuam (flash). Se reiniciou no meio de um café, o serial avisa e o café é descartado.

### Resumo: quem seleciona o quê em cada tela

| Tela | POT | BT2 curto | BT2 1,5 s | BT1 curto | BT1 3 s |
|---|---|---|---|---|---|
| Desligada | — | aviso "Ligue a chave DIP" | idem | idem | idem |
| Economia | — | acorda | acorda | acorda | acorda |
| Aquecendo | receita | café na fila (ou tira) | dupla na fila | próxima página | manutenção |
| Pronta | receita | faz a receita | faz a dupla | próxima página | manutenção |
| Preparando | vazão (mL/s) | — | — | cancela | — |
| Café pronto | — | fecha a tela | faz a dupla | fecha a tela | manutenção |
| Erro | receita | tenta de novo | tenta a dupla | próxima página | manutenção |
| Manutenção | quantidade | confirma | — | água ↔ cápsulas | sai |

A **chave DIP** vale em qualquer tela: ON liga, OFF desliga tudo na hora.

## 7. Roteiro para a apresentação (5 minutos)

1. Ligue com a **fonte de bancada** e o USB, com a chave DIP em OFF. A tela de abertura mostra a
   xícara enchendo e os LEDs fazem o autoteste (vermelho, verde, azul). Depois aparece a carinha
   dormindo com a temperatura e a umidade do DHT11.
2. Aperte um botão com a chave em OFF: o OLED pede "Ligue a chave DIP".
3. Chave DIP em ON: 3 bipes e a máquina entra em **aquecendo**. Mostre o termômetro, a
   temperatura inicial vinda do DHT11, o relé clicando, a chama no OLED e o LED vermelho.
4. Aperte BT2 durante o aquecimento: o café vai para a **fila** (LED azul) e começa sozinho
   quando chegar a 86 °C.
5. No preparo, mostre as gotas e a xícara enchendo, e o LED azul piscando no ritmo da água. **Gire o POT** para mudar a vazão em mL/s e veja o PWM no J5 mudar.
6. Café pronto: carinha apaixonada, corações e os LEDs girando nas três cores.
7. Aperte BT1 para passar as páginas: controles, estoque, sensores, estatísticas e **FreeRTOS**.
8. Escolha lungo no POT e segure BT2 (duplo, 220 mL) até faltar água: tela de **erro** com a
   carinha triste e LED vermelho. Segure BT1 3 s, reponha água e cápsulas com o POT e o BT2, e
   segure BT1 de novo para sair.
9. No meio de um café, passe a **chave DIP para OFF**: tudo desliga na hora e só a água usada é
   descontada.
10. Reinicie a placa: o estoque e o número de cafés continuam (NVS).

## 8. Compilar e gravar

```bash
idf.py set-target esp32      # só na primeira vez
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor     # no Windows: -p COM3
```

O monitor serial mostra cada troca de estado, a extração a cada 10 mL e o estoque.
Para apagar o estoque e as estatísticas: `idf.py -p /dev/ttyUSB0 erase-flash`.

Todos os parâmetros (receitas, vazões, temperaturas, tempos) estão em `main/config_cafeteira.h`.
Os pinos estão só em `components/placa_pinos/include/placa_pinos.h`.

## 9. Apresentação só com USB (sem a fonte de bancada)

Sem o fusível de entrada, a placa não recebe os 15–18 V. Pelo USB o ESP32 tem 3,3 V, então
funcionam **OLED, LEDs, botões, chave DIP, potenciômetro, DHT11 e o monitor serial**. Ficam sem
efeito físico o **buzzer, o relé (resistência) e a bomba (PWM no J5)**, porque eles ficam do
lado de potência, depois dos optoacopladores.

**O firmware roda exatamente igual.** As tasks do relé, da bomba e do buzzer continuam
decidindo e mandando sinal para os GPIOs. O que muda é que não há energia do outro lado para
o relé clicar, o buzzer tocar ou a carga ligar. A temperatura continua subindo na tela,
porque ela é calculada, não medida.

**Dica para provar que os sinais existem:** com um multímetro entre o GND e o pino do ESP32,
o **GPIO19 (relé)** mostra 3,3 V quando a chama aparece no OLED e 0 V quando some. O **GPIO32
(bomba)** mostra uma tensão média que acompanha a vazão: cerca de 1,6 V a 2,0 mL/s (50 %). O
**GPIO13 (buzzer)** dá um pulso de 3,3 V a cada bipe.

### 9.1 Roteiro da demonstração

| # | O que fazer | O que aparece (USB) | O que dizer sobre a fonte de bancada |
|---|---|---|---|
| 1 | Chave DIP em OFF. Conecte o USB e abra o monitor serial | LEDs vermelho, verde e azul em sequência; xícara enchendo no OLED; no serial, cada periférico "OK" e a leitura do DHT11 | "Todos os drivers são configurados por struct (`gpio_config_t`, ADC, I2C, LEDC, UART) antes de criar as tasks." |
| 2 | Mostre a tela desligada | Carinha dormindo, temperatura e umidade do DHT11 | "O DHT11 é lido a cada 2 s por uma task própria. A temperatura dele é o ponto de partida da água." |
| 3 | Aperte BT1 ou BT2 | Rodapé "Ligue a chave DIP" | "A chave DIP é o liga/desliga de verdade. Sem ela, nada liga." |
| 4 | Chave DIP em ON | Tela AQUECENDO: termômetro subindo, chama no topo, LED vermelho piscando | "Com a fonte, aqui o relé K1 fecha e liga a resistência, e o buzzer dá 3 bipes. O relé é isolado por um PC817 e tem diodo de roda livre." |
| 5 | Gire o POT de ponta a ponta | Receita muda no topo da próxima tela (e no serial) | "O POT é lido pelo ADC1 com média de 16 amostras e histerese, para não trocar sozinho." |
| 6 | Aperte BT2 durante o aquecimento | LED azul acende, rodapé "Café na fila!" | "O botão não chama a função direto: ele manda um evento pela fila." |
| 7 | Espere chegar a 86 °C | Tela PRONTA, LED verde. O café da fila começa sozinho | "Com a fonte, o termostato liga e desliga o relé entre 84 e 86 °C. Veja o LED vermelho e a chama acendendo de vez em quando: é o sinal do relé." |
| 8 | Durante o café, gire o POT | Vazão em mL/s muda, aparece "POT", o tempo restante muda, LED azul pisca no ritmo | "Com a fonte, a bomba no J5 receberia PWM proporcional: 2,0 mL/s é 50 %, 4,0 mL/s é 100 %." |
| 9 | Espere terminar | Carinha com corações, LEDs girando, "#N café" | "Com a fonte, o buzzer toca a música de café pronto. A água e a cápsula foram gravadas na flash." |
| 10 | BT1 algumas vezes | Páginas: Controles, Estoque, Sensores, Números, FreeRTOS | Na página **Sensores**: "Resistência LIGADA/desligada e Bomba X % são os comandos que estão indo para os GPIOs." Na **FreeRTOS**: "o número de tasks inclui as 10 da cafeteira e as do sistema, como as IDLE de cada núcleo." |
| 11 | BT1 segurado 3 s, repor com POT e BT2 | Tela de manutenção | "Pressão longa é medida dentro da task dos botões, sem travar nada." |
| 12 | Faça um café e passe a chave DIP para OFF no meio | Tudo desliga na hora | "Com a fonte, a resistência e a bomba seriam cortadas na mesma hora. Só a água que já saiu é descontada." |
| 13 | Aperte o botão EN (reset) da placa | Estoque e número de cafés continuam | "Fica tudo salvo na NVS, a memória flash do ESP32." |

### 9.2 Explicação do código (para falar ao professor)

**Ideia geral:** cada periférico tem uma task, e uma task central, a `task_maquina`, decide
tudo. As tasks conversam por **duas filas**, **um semáforo binário** e **um mutex**. A máquina
nunca mexe direto num pino: ela só decide ("resistência ligada", "bomba a 50 %"), e a task do
periférico aplica.

**As tasks (criadas em `main/main.c`)**

| Task | Prioridade | O que faz, em uma frase |
|---|---|---|
| `task_botoes` | 4 (a maior) | A cada 10 ms lê BT1, BT2 e a chave DIP, faz o debounce e manda eventos para a fila |
| `task_maquina` | 3 | O cérebro: espera eventos na fila e, a cada 50 ms, atualiza aquecimento, café e inatividade |
| `task_potenciometro` | 3 | A cada 50 ms lê o POT (média de 16 leituras) |
| `task_dht11` | 3 | A cada 2 s lê temperatura e umidade |
| `task_aquecedor` | 2 | A cada 100 ms calcula a temperatura do bloco e liga ou desliga o relé (termostato) |
| `task_bomba` | 2 | A cada 50 ms aplica o PWM da bomba com rampa suave |
| `task_leds` | 2 | A cada 50 ms escolhe o padrão dos LEDs pelo estado |
| `task_buzzer` | 2 | Fica dormindo na fila de sons e toca quando chega um pedido |
| `task_uart_ext` | 1 | Manda os dados a cada 1 s pelo J4 e recebe comandos |
| `task_oled` | 1 (a menor) | Desenha a tela umas 10 vezes por segundo |

**Por que essas prioridades:** o botão (4) nunca pode ser perdido. A máquina (3) decide logo
em seguida. Os atuadores (2) aplicam. A tela (1) é a mais lenta, porque mandar um quadro pelo
I2C leva uns 25 ms, então ela pode esperar.

**Os recursos do RTOS (criados em `main/cafeteira.c`, antes das tasks)**

```c
xMutexEstado  = xSemaphoreCreateMutex();                              // protege o estado
xFilaEventos  = xQueueCreate(TAMANHO_FILA_EVENTOS, sizeof(evento_t)); // botões -> máquina
xFilaSons     = xQueueCreate(TAMANHO_FILA_SONS, sizeof(som_t));       // qualquer -> buzzer
xSemaforoTela = xSemaphoreCreateBinary();                             // máquina -> OLED
```

- **Fila de eventos (10 posições):** botões, chave DIP e UART colocam um evento, e a máquina
  tira. Se a máquina estiver ocupada, o clique espera na fila e não se perde.
- **Fila de sons (6 posições):** quem quer um bipe só coloca o pedido e segue a vida. A
  `task_buzzer` fica bloqueada em `xQueueReceive(xFilaSons, &som, portMAX_DELAY)` e só acorda
  quando chega um som.
- **Semáforo binário da tela:** quando algo muda, a máquina dá um `xSemaphoreGive` e a
  `task_oled`, que estava esperando no `xSemaphoreTake`, redesenha na hora.
- **Mutex do estado:** a struct `cafeteira_t` é lida por várias tasks. O mutex garante que
  ninguém leia um valor pela metade enquanto outra task escreve. Cada campo tem uma única task
  que escreve nele.

**O caminho de um clique, do botão até a tela**

1. **`task_botoes`** percebe que BT2 ficou apertado por 40 ms (debounce) e foi solto:
   ```c
   cafeteira_enviar_evento(b->evt_clique);   // por dentro: xQueueSend(xFilaEventos, &evento, 0)
   ```
2. **`task_maquina`** estava dormindo na fila, sem gastar CPU, e acorda com o evento:
   ```c
   bool chegou = xQueueReceive(xFilaEventos, &evento, pdMS_TO_TICKS(PERIODO_MAQUINA_MS)) == pdTRUE;
   if (chegou) tratar_evento(evento.tipo);
   ```
   O timeout de 50 ms faz a mesma task também cuidar do que depende do tempo.
3. A máquina decide "fazer café": desconta a cápsula, grava na flash e muda o estado.
4. Ela **publica** a decisão no estado compartilhado, protegido pelo mutex:
   ```c
   cafeteira_bloquear();      // xSemaphoreTake(xMutexEstado, portMAX_DELAY)
   c->estado = m.estado;  c->bomba_duty_alvo = m.bomba_duty_alvo;  /* ... */
   cafeteira_liberar();       // xSemaphoreGive(xMutexEstado)
   ```
5. Pede um som pela fila (`cafeteira_tocar(SOM_CONFIRMAR)`) e avisa a tela pelo semáforo:
   ```c
   cafeteira_redesenhar();    // xSemaphoreGive(xSemaforoTela)
   ```
6. **`task_oled`** acorda na hora, copia o estado com o mutex e desenha com a cópia:
   ```c
   xSemaphoreTake(xSemaforoTela, pdMS_TO_TICKS(QUADRO_MS));
   cafeteira_copiar(&copia);
   telas_desenhar(&copia, quadro++);
   ```
   Desenhar com uma cópia evita segurar o mutex durante os 25 ms do I2C.
7. Ao mesmo tempo, **`task_bomba`** lê `bomba_duty_alvo` e aplica o PWM no GPIO32, e
   **`task_leds`** passa o LED azul a piscar. Nenhuma delas sabe que o pedido veio de um botão.

**Frases curtas para fechar**
- "As tasks periódicas usam `vTaskDelayUntil`, que mantém o período exato sem acumular atraso."
- "A UART manda comandos na mesma fila dos botões, então a máquina não sabe se o pedido veio do
  botão ou do computador. Isso é o desacoplamento do RTOS."
- "Se eu tirar a fonte, como hoje, o código não muda nada: só falta energia do lado de potência."


---

## 10. Tour pelo código no VS Code (apresentação com perguntas do professor)

A apresentação é feita com o VS Code aberto, passeando pelos arquivos enquanto o professor
pergunta. Esta seção é o roteiro: a ordem dos arquivos, o que mostrar em cada um, o que falar
e as perguntas prováveis com a resposta curta.

### 10.0 Atalhos do VS Code para achar tudo rápido

| Atalho | Para quê |
|---|---|
| `Ctrl+P` | Abrir arquivo pelo nome (ex.: `task_maquina`) |
| `Ctrl+Shift+O` | Lista as funções **do arquivo aberto** (ex.: digite `tratar_evento`) |
| `Ctrl+T` | Procura uma função **em todo o projeto** |
| `F12` ou `Ctrl+clique` | Ir para a definição (ex.: clicar em `cafeteira_tocar`) |
| `Alt+←` | Voltar para onde estava |
| `Shift+F12` | Todas as referências (ex.: "quem usa `xFilaEventos`?") |
| `Ctrl+Shift+F` | Buscar texto no projeto (ex.: `cafeteira_bloquear`) |
| `Ctrl+=` | Aumentar a fonte para o professor enxergar |

**Antes de começar:** feche todas as abas, abra a pasta do repositório, aumente a fonte, deixe
um terminal com o monitor serial (`idf.py -p COMx monitor`) e a placa já gravada e ligada.

### 10.1 Ordem do tour (do geral para o específico)

**1) Árvore de pastas (Explorer).** Mostre `components/` (um driver por periférico),
`main/tasks/` (uma task por periférico), `main/ui/` (telas do OLED), `main/cafeteira.c/.h`
(estado e recursos do RTOS) e `main/config_cafeteira.h` (parâmetros).
- *Fale:* "Separamos **driver** (como conversar com o hardware) de **task** (quando e por quê).
  A task nunca mexe em registrador; o driver nunca decide nada."
- *Pergunta provável:* "Por que `components`?" → "É o sistema de componentes do ESP-IDF: cada
  pasta tem seu `CMakeLists.txt` e vira uma biblioteca reaproveitável. O driver do DHT11 serve
  para qualquer projeto."

**2) `components/placa_pinos/include/placa_pinos.h`.** O mapa de GPIOs da placa, num só lugar.
- *Fale:* "Todos os pinos estão aqui. Se a placa mudar, só este arquivo muda."
- *Perguntas:* "Por que o POT no 34?" → "É ADC1 (o ADC2 conflita com o Wi-Fi) e o 34 é só
  entrada, sem pull interno, ideal para analógico." · "Algum pino de strapping?" → "Não: os
  strapping do ESP32 são 0, 2, 5, 12 e 15 e não usamos nenhum."

**3) `main/main.c` → `app_main`.** A ordem: `cafeteira_criar_recursos()` →
`configurar_perifericos()` → 10× `xTaskCreate`.
- *Fale:* "Primeiro criamos mutex, filas e semáforo; depois configuramos os drivers por struct;
  por último as tasks, com prioridade 4 para entradas, 3 controle, 2 atuadores, 1 interface."
- *Perguntas:* "Por que criar os recursos antes?" → "Se uma task usar uma fila que ainda não
  existe, o sistema trava; o `configASSERT` garante que tudo foi criado." · "Por que o OLED
  tem a menor prioridade?" → "Um quadro leva ~25 ms no I2C; ele pode esperar, o botão não." ·
  "O que acontece com o `app_main` depois?" → "Ele retorna e a task principal é apagada; quem
  roda são as 10 tasks."

**4) `main/cafeteira.h`.** Mostre os `enum` (`EST_...`, `EVT_...`) e a struct `cafeteira_t`.
- *Fale:* "Este é o estado compartilhado. Toda task lê ou escreve aqui, sempre com o mutex."
- *Pergunta:* "Quem escreve cada campo?" → "Os comentários da struct dizem a task dona de cada
  grupo de campos" (mostrar o `// task_maquina` acima dos campos).

**5) `main/cafeteira.c`** (`Ctrl+Shift+O`): `cafeteira_criar_recursos`,
`cafeteira_bloquear`/`cafeteira_liberar`, `cafeteira_copiar`, `cafeteira_enviar_evento`,
`cafeteira_tocar`, `cafeteira_redesenhar`.
- *Fale:* "Todas as primitivas do RTOS ficam escondidas atrás dessas funções pequenas."
- *Perguntas:* "Mutex ou semáforo binário, qual a diferença?" → "Mutex tem dono e herança de
  prioridade, serve para proteger dado. O binário não tem dono, serve para sinalizar; usamos
  para acordar o OLED." · "Por que `xQueueSend` com timeout 0?" → "Quem envia nunca trava; se a
  fila estiver cheia, o evento é descartado." · "Por que copiar o estado?" → "Os leitores
  seguram o mutex só durante a cópia e desenham a partir dela, sem bloquear ninguém."

**6) `main/tasks/task_botoes.c`:** `debounce`, `atualizar_botao`, `task_botoes`.
- *Fale:* "Polling a cada 10 ms com `vTaskDelayUntil`; o estado só é aceito depois de 40 ms
  estável. O clique sai ao soltar; o longo sai na hora em que bate o tempo."
- *Perguntas:* "Por que não interrupção?" → "O contato gera dezenas de bordas; com polling o
  ruído não gasta interrupção, e debounce e pressão longa ficam no mesmo lugar. Resposta em
  menos de 50 ms." · "E se ligar com o botão apertado?" → "No início todos começam como
  `longo_enviado = true`, então não gera clique."

**7) `main/tasks/task_maquina.c`** (o arquivo central; use `Ctrl+Shift+O`):
1. `task_maquina` → o `while(1)` com `xQueueReceive(..., 50 ms)`: "acorda por evento ou a
   cada 50 ms".
2. `tratar_evento` → os primeiros `if`: "chave OFF vale em qualquer estado".
3. `mudar_estado` → "toda transição passa aqui e aparece no serial".
4. `atualizar_periodico` → transições por tempo/sensor (aquecendo → pronta, 90 s → ECO).
5. `iniciar_preparo` → "confere água, cápsula e flash antes de começar".
6. `atualizar_preparo` → `m.volume_ml += m.vazao_ml_s * dt_s`: "integramos mL/s no tempo".
- *Perguntas:* "Por que a variável `m` local?" → "A máquina trabalha numa cópia e publica no
  fim do ciclo (`publicar`), então ninguém vê estado pela metade." · "Como sabe que o café
  acabou?" → "Quando o volume integrado chega no alvo, `terminar_preparo`." · "O que é a
  fila de café?" → `alternar_fila`: "pedido feito aquecendo espera e começa sozinho." ·
  "Como escolhe a receita?" → `pot_zona`: "4 zonas com histerese de 150 para não oscilar."

**8) `main/tasks/task_aquecedor.c`.** Mostre o comentário do topo (a equação) e o bloco do
termostato.
- *Fale:* "Não há sensor na água, então o bloco é simulado pela Lei de Newton, com Euler a
  cada 100 ms. O DHT11 dá a temperatura ambiente. O relé é real, com histerese de 84 a 86 °C."
- *Perguntas:* "Por que histerese?" → "Sem ela o relé bateria várias vezes por segundo em
  volta de 86 °C." · "A temperatura é real?" → "A ambiente é (DHT11); a do bloco é calculada,
  e por isso o período exato do `vTaskDelayUntil` importa." · "O relé dá conta durante o
  café?" → "Sim: na vazão máxima a água tira 2,4 °C/s e a resistência dá 2,8 °C/s."

**9) `main/tasks/task_bomba.c` + `components/carga_pwm/carga_pwm.c`** (`carga_pwm_configurar`).
- *Fale:* "LEDC a 200 Hz e 10 bits; duty proporcional à vazão (4 mL/s = 100 %), com rampa de
  5 % a cada 50 ms."
- *Perguntas:* "Por que 200 Hz?" → "O PC817 é lento; em frequência alta as bordas distorcem o
  duty." · "Por que rampa?" → "Soft start: motor não gosta de degrau."

**10) `components/potenciometro/potenciometro.c` + `main/tasks/task_potenciometro.c`.**
- *Fale:* "`adc_oneshot` com atenuação de 12 dB e calibração line fitting do eFuse; a task
  faz média de 16 leituras descartando a maior e a menor."
- *Perguntas:* "Isso é o recomendado pela Espressif?" → "Sim, é a API do IDF v5 e o esquema
  de calibração suportado no ESP32." · "Lê a tensão até 3,3 V?" → "Com 12 dB a faixa precisa
  vai até ~2,45 V; como usamos o valor proporcional para escolher zonas, isso não atrapalha."

**11) `components/dht11/dht11.c` → `dht11_ler`** + `main/tasks/task_dht11.c`.
- *Fale:* "Protocolo de um fio por software, com a parte de microssegundos numa seção
  crítica, timeout em toda espera e checksum."
- *Pergunta:* "A Espressif recomenda isso?" → "Não há driver oficial de DHT11. A doc pede
  seção crítica curta: a nossa tem ~5 ms a cada 2 s, muito abaixo do watchdog de 300 ms.
  Sabemos que a alternativa por hardware é o RMT; escolhemos o bit-bang pela simplicidade."

**12) `main/tasks/task_leds.c` e `main/tasks/task_buzzer.c`.**
- *Fale:* "LEDs são periódicos (50 ms), só leem uma cópia do estado. O buzzer é aperiódico:
  dorme em `xQueueReceive(..., portMAX_DELAY)` até alguém pedir som."
- *Perguntas:* "Por que fila para o buzzer?" → "Um som dura até 1 s de `vTaskDelay`; com a
  fila, quem pede não espera." · "Por que o buzzer não toca agora?" → "Ele é de 5 V e vem da
  alimentação de potência; só pelo USB não toca."

**13) `main/tasks/task_oled.c` → `xSemaphoreTake(xSemaforoTela, 100 ms)`**, depois
`main/ui/telas.c` → `telas_desenhar` e o comentário do gabarito, e `components/oled/oled.c`
→ `oled_atualizar`.
- *Fale:* "Desenha num framebuffer de 1 KB na RAM e manda tudo de uma vez pelo `i2c_master`
  a 400 kHz. Acorda pelo semáforo quando o estado muda ou a cada 100 ms para animar."
- *Perguntas:* "Por que framebuffer?" → "Evita piscar: a tela nunca aparece meio desenhada." ·
  "Como as telas ficaram padronizadas?" → "Gabarito único (topo, conteúdo, rodapé) com
  constantes como `CARA_RAIO` e as funções `topo` e `rodape`."

**14) `main/estoque.c` + `confirmar_estoque` (em `task_maquina.c`).**
- *Fale:* "Um blob versionado na NVS com commit. A RAM só muda depois que a flash confirmou.
  Durante o café grava a cada 10 mL e marca `preparando`."
- *Pergunta:* "E se reiniciar no meio do café?" → "Ao ligar, `preparando` está 1: descarta o
  café, e a água erra menos de 10 mL" (dá para mostrar com o botão EN).

**15) `main/tasks/task_uart_ext.c` → `tratar_comando`.**
- *Fale:* "Os comandos da UART entram na mesma fila dos botões; a máquina não sabe de onde
  veio o pedido. E a cada 1 s sai uma linha CSV de telemetria."

**16) `main/config_cafeteira.h`** (para fechar).
- *Fale:* "Todos os números do projeto num lugar só, com `_Static_assert` para pegar
  configuração impossível na compilação (ex.: receita dupla maior que o tanque)."

### 10.2 "Se ele perguntar X, abra Y"

| Se o professor perguntar... | Abra | Mostre |
|---|---|---|
| Onde as tasks são criadas / prioridades | `main.c` | `app_main` |
| Onde está a fila / o semáforo / o mutex | `cafeteira.c` | `cafeteira_criar_recursos` |
| Quem usa a fila de eventos | qualquer arquivo | `Shift+F12` em `xFilaEventos` |
| Como funciona o debounce | `task_botoes.c` | `debounce` |
| Diferença entre `vTaskDelay` e `vTaskDelayUntil` | `task_bomba.c` | o fim do `while` (`vTaskDelayUntil`) e compare com `task_dht11.c` (`vTaskDelay`) |
| Como a máquina de estados funciona | `task_maquina.c` | `tratar_evento` e `atualizar_periodico` |
| Como a vazão vira volume | `task_maquina.c` | `atualizar_preparo` |
| Como o DHT11 é usado | `task_aquecedor.c` | a variável `amb` e a equação |
| Termostato / relé | `task_aquecedor.c` + `components/rele/rele.c` | o bloco "Termostato com histerese" e `rele_definir` |
| PWM | `components/carga_pwm/carga_pwm.c` | `carga_pwm_configurar` |
| ADC / calibração | `components/potenciometro/potenciometro.c` | `potenciometro_configurar` |
| Protocolo do DHT11 | `components/dht11/dht11.c` | `dht11_ler` |
| I2C / OLED | `components/oled/oled.c` | `i2c_placa_configurar` e `oled_atualizar` |
| Por que a tela não trava o sistema | `task_oled.c` | `xSemaphoreTake` + `cafeteira_copiar` |
| Flash / o que acontece no reset | `estoque.c` + `task_maquina.c` | `estoque_iniciar`, `confirmar_estoque` |
| Comandos pela serial | `task_uart_ext.c` | `tratar_comando` |
| Onde mudo uma receita ou um tempo | `config_cafeteira.h` | `ESPRESSO_ML`, `DEBOUNCE_MS`, `TEMP_ALVO_C` |
| Qual a diferença para a versão anterior | seção 4 deste arquivo | super loop de 20 ms × 10 tasks |
| Quantas tasks rodam de verdade | placa (BT1 até a página FreeRTOS) | `uxTaskGetNumberOfTasks()` mostra mais de 10, por causa das tasks do próprio IDF (IDLE, esp_timer, ipc) |

### 10.3 Dicas para a demonstração junto com o código

- Com o código da `task_maquina` aberto em `mudar_estado`, gire a chave DIP e mostre a linha
  `[ESTADO] DESLIGADA -> AQUECENDO` aparecendo no monitor serial.
- Com `task_aquecedor.c` aberto, deixe a cafeteira em PRONTA e mostre o LED vermelho piscando
  sozinho quando o termostato religa.
- Com `task_leds.c` aberto em `EST_PREPARANDO`, mexa no POT durante o café e mostre o azul
  acelerando com a vazão.
