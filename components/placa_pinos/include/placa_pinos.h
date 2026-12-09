/*
 * placa_pinos.h - mapa de pinos da placa GRUSEMB (tirado do .kicad_pcb)
 * se mudar algum pino, muda só aqui
 */
#pragma once

#include "driver/gpio.h"

// --- saidas ---
#define PINO_LED1           GPIO_NUM_26   // D2 via R3 220R (ativo em 1)
#define PINO_LED2           GPIO_NUM_27   // D3 via R4
#define PINO_LED3           GPIO_NUM_14   // D4 via R5
#define PINO_BUZZER         GPIO_NUM_13   // Q2 -> BZ1 (buzzer ativo 5V)
#define PINO_RELE           GPIO_NUM_19   // PC817 U6 -> Q3 -> bobina K1
#define PINO_PWM_CARGA      GPIO_NUM_32   // PC817 U1 -> MOSFET Q1 -> J5

// --- entradas (pull-up 10k, apertado/ligado = 0) ---
#define PINO_BOTAO1         GPIO_NUM_23   // SW1
#define PINO_BOTAO2         GPIO_NUM_18   // SW2
#define PINO_CHAVE          GPIO_NUM_4    // SW3 chave DIP

// --- analogica ---
#define PINO_POT            GPIO_NUM_34   // RV1, ADC1 canal 6 (só entrada)

// --- DHT11 ---
#define PINO_DHT11          GPIO_NUM_25   // U2 (pull-up 4k7)

// --- I2C (OLED + J2 e J3) ---
#define PINO_I2C_SDA        GPIO_NUM_21   // pull-up 4k7
#define PINO_I2C_SCL        GPIO_NUM_22   // pull-up 4k7

// --- UART externa (J4: 1=+5V 2=GND 3=TX 4=RX) ---
#define PINO_UART_TX        GPIO_NUM_17   // J4 pino 3
#define PINO_UART_RX        GPIO_NUM_16   // J4 pino 4
