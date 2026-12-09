# Cafeteira de cápsula c/ FreeRTOS - placa GRUSEMB

Trab. de Sistemas Embarcados (Etapa 2). ESP32 DevKit 38 pinos + ESP-IDF 5.5.

- `components/` drivers de cada periférico (LEDs, botões, buzzer, relé, pot, DHT11, OLED, PWM, UART)
- `main/cafeteira.c` estado compartilhado (mutex), filas e semáforo
- `main/tasks/` 1 task por periférico + máquina de estados
- `main/ui/` telas do OLED (`docs/telas_oled.png`)

```bash
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

Controles: DIP liga/desliga | POT escolhe receita/vazão | BT2 café (segurar = duplo) | BT1 página/cancela (3s = manutenção)
