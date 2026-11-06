# AquaTrace: Nodo de Adquisición y Emuladores de Sensores

Este repositorio contiene el firmware para el nodo principal (Boya) implementado con FreeRTOS y dos emuladores de hardware en ESP32, diseñados para simular y procesar variables fisicoquímicas del agua (Oxígeno Disuelto y Turbidez) sin requerir los sensores industriales físicos durante la fase de desarrollo.

El ecosistema está construido bajo una arquitectura cooperativa no bloqueante en C++ (framework Arduino / FreeRTOS), utilizando temporización basada en `millis()` y colas/tareas en segundo plano para garantizar una adquisición continua en tiempo real.

---

## 🏗️ Arquitectura del Sistema

El sistema distribuido está integrado por tres microcontroladores principales:

1. **Nodo Principal (Boya):** Concentrador y orquestador que lee todos los sensores físicos/emulados, georreferencia los datos y los empaqueta para su transmisión.
2. **Emulador OD:** ESP32 que simula el sensor analógico de Oxígeno Disuelto DFRobot SEN0237-A.
3. **Emulador Turbidez:** ESP32/ESP32-CAM que simula el sensor digital Modbus-RTU SEN0710.

---

## 1. Nodo Principal (Boya)

Actúa como el centro de adquisición de datos físicoquímicos y espacio-temporales.

### 📌 Mapeo Completo de Pines (Pinout Boya)

| Periférico / Sensor | Tipo de Interfaz | Pin ESP32 (Boya) | Descripción / Protocolo |
| :--- | :--- | :--- | :--- |
| **Sensor de pH (PH-4502C)** | Entrada Analógica | `GPIO 34` | ADC1 (12 bits, atenuación 11 dB) con lectura promediada. |
| **Sensor de Temperatura (DS18B20)** | Bus Digital | `GPIO 4` | Bus 1-Wire no bloqueante. |
| **GPS (NEO-6M / M8N)** | Serie Hardware | `GPIO 25` (RX2) <br> `GPIO 26` (TX2) | UART2 a 9600 baudios. Procesa tramas NMEA en segundo plano. |
| **Oxígeno Disuelto (SEN0237-A / Emulador)** | Entrada Analógica | `GPIO 35` | ADC1 (12 bits, atenuación 11 dB). Voltaje de 0.0V a 3.3V. |
| **Turbidez (SEN0710 / Emulador)** | Serie / Modbus RTU | `GPIO 16` (RX1) <br> `GPIO 17` (TX1) <br> `GPIO 27` (DE/RE) | UART1 a 9600 baudios (8N1). Pin 27 para control de flujo RS485. |
| **RTC (DS1302)** | ThreeWire | Pines RTC DAT, CLK, RST | Mantiene fecha y hora local (Zona -05:00 Colombia) como respaldo del GPS. |
| **Consola Serial / Debug** | Serie USB | `GPIO 1` (TX0) <br> `GPIO 3` (RX0) | Monitor Serie a 115200 baudios. |

### ⚙️ Funcionamiento
* **Muestreo:** Lee los sensores cada 2 segundos (`INTERVALO_LECTURA_MS = 2000`).
* **Concurrencia:** La lectura del GPS y la transmisión vía WiFi/HTTP o LoRa se ejecutan en segundo plano (vía FreeRTOS/queues) para evitar bloquear el ciclo de adquisición.
* **Resiliencia:** Maneja estados `NAN` / `null` en caso de fallos de sensor o falta de fijación GPS.

---

## 2. Emulador de Oxígeno Disuelto (SEN0237-A)

Simula la respuesta galvánica/óptica del sensor analógico SEN0237-A mediante el DAC del ESP32.

* **Funcionamiento:** Calcula el valor de OD (mg/L) mediante una caminata aleatoria (*Random Walk*) y lo convierte a milivoltios respetando la curva de saturación por temperatura (35 mV/°C). Escribe el código equivalente en el DAC.
* **Conexión:**
  * `GPIO 25` (DAC1) Emulador ➔ `GPIO 35` (ADC) Boya.
  * `GND` Emulador ➔ `GND` Boya *(Masa común obligatoria)*.
* **Baudrate Consola:** 115200 baudios.

---

## 3. Emulador de Turbidez (SEN0710)

Simula la interfaz digital del sensor fotométrico de turbidez actuando como Esclavo Modbus-RTU (ID 1).

* **Funcionamiento:** Escucha solicitudes Modbus (Function Code `0x03`, Registro `0x0000`), empaqueta la turbidez simulada (NTU) y responde calculando el CRC16 Modbus en tiempo real.
* **Conexión Directa (Pruebas de Escritorio sin MAX485):**
  * `GPIO 17` (TX) Emulador ➔ `GPIO 16` (RX1) Boya.
  * `GPIO 16` (RX) Emulador ➔ `GPIO 17` (TX1) Boya.
  * `GND` Emulador ➔ `GND` Boya.
  * *Nota:* En conexión directa TTL (3.3V), el pin `GPIO 27` (DE/RE) de la boya se deja flotante.
* **Comandos de Consola (115200 baudios):**
  * `s`: Simula un vertimiento inyectando un pico instantáneo de turbidez.
  * `l`: Habilita el registro detallado (*log*) de tramas Modbus RX/TX.

---

## 🔗 Diagrama de Interconexión en Mesa (Sin Módulos Extra)

```text
  +-----------------------+              +-----------------------+
  |   ESP32 (EMULADOR OD) |              |      ESP32 (BOYA)     |
  |                       |              |                       |
  |  GPIO 25 (DAC) -------+------------->| GPIO 35 (PIN_OD)      |
  |  GND -----------------+------------->| GND                   |
  +-----------------------+              |                       |
                                         | GPIO 34 (PIN_PH)      |
  +-----------------------+              | GPIO 4  (PIN_TEMP)    |
  | ESP32 (EMUL. TURBIDEZ)|              |                       |
  |                       |              | GPIO 25 (GPS RX2)     |
  |  GPIO 17 (TX) --------+------------->| GPIO 16 (MODBUS RX1)  |
  |  GPIO 16 (RX) <-------+--------------| GPIO 17 (MODBUS TX1)  |
  |  GND -----------------+------------->| GPIO 26 (GPS TX2)     |
  +-----------------------+              | GPIO 27 (RS485 DE/RE) |
                                         +-----------------------+
```

---

## ⚠️ Puntos Críticos de Integración

1. **Referencia de Masa (GND Compartido):** Todos los microcontroladores involucrados deben compartir el mismo punto de masa. De lo contrario, el ADC leerá ruido flotante y la señal serie RS485/UART fallará con errores de CRC.
2. **Nivel Lógico TTL:** Las comunicaciones directas entre puertos UART operan a nivel de 3.3V. No conectar salidas de 5V directamente a las entradas del ESP32.