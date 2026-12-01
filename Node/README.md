# AquaTrace — Firmware del Nodo Principal (ESP32)

Este repositorio contiene el firmware principal del nodo de adquisición **AquaTrace**, desarrollado en C++ sobre la plataforma **PlatformIO** (VS Code) utilizando el framework **Arduino** y el sistema operativo en tiempo real **FreeRTOS** para la placa **DOIT ESP32 DEVKIT V1** (`esp32doit-devkit-v1`).

---

## 🏗️ Arquitectura de Software

El sistema está diseñado bajo una arquitectura multitarea determinista y no bloqueante apoyada en FreeRTOS:

```
                      +-----------------------------+
                      |   vTaskGpsProcess (Prio 1)  |
                      | Decodificación asíncrona    |
                      +--------------+--------------+
                                     |
                                     v
                      +-----------------------------+
                      | vTaskSensorSampling (Prio 2)|
                      | Adquisición cada 2000 ms    |
                      +--------------+--------------+
                                     |
                       ¿Envío de trama exitoso?
                                     |
                    +----------------+----------------+
                    |                                 |
                  [ Sí ]                            [ No ]
                    |                                 |
                    v                                 v
   +---------------------------------+  +----------------------------+
   |  Transmisión activa en línea    |  | Almacenamiento local       |
   |  (Si hay cola pendiente, envía  |  | LittleFS Flash binario     |
   |   lote de 3 registros/ciclo)    |  | (`/pending_measurements`)  |
   +---------------------------------+  +----------------------------+
```

### Tareas FreeRTOS (`src/main.cpp`)
* **`vTaskGpsProcess` (Prioridad 1, Stack: 2048 bytes):** Tarea asíncrona de alta frecuencia que procesa el búfer del puerto serie del GPS ($5\text{ ms}$ de intervalo cediendo CPU) para evitar pérdida de tramas NMEA.
* **`vTaskSensorSampling` (Prioridad 2, Stack: 4096 bytes):** Tarea periódica ejecutada cada $2000\text{ ms}$ (`READ_INTERVAL_MS`) encargada de realizar el muestreo de sensores, empaquetar la estructura `Measurement`, gestionar la impresión en consola y controlar la lógica *Store-and-Forward*.

---

## 📂 Estructura del Proyecto

```text
AquaTrace/
├── platformio.ini         # Configuración de entorno, placa, dependencias y baudrate
├── include/               # Archivos de cabecera (.h)
│   ├── Config.h           # Pines GPIO, velocidades baudios y parámetros de calibración
│   ├── Measurement.h      # Estructura de datos unificada del nodo
│   ├── Storage.h          # Interfaz del sistema de almacenamiento LittleFS
│   ├── PhSensor.h         # Driver para sensor de pH
│   ├── TemperatureSensor.h# Driver para DS18B20 (OneWire)
│   ├── ODSensor.h         # Driver para Oxígeno Disuelto
│   ├── TurbiditySensor.h  # Driver Modbus RTU RS485 para Turbidez
│   ├── GpsSensor.h        # Driver para módulo GPS NEO-6M
│   ├── RtcSensor.h        # Driver para RTC DS1302
│   └── Transmission.h     # Interfaz de capa de transmisión
└── src/                   # Archivos fuente (.cpp)
    ├── main.cpp           # Punto de entrada, inicialización y tareas FreeRTOS
    ├── Storage.cpp        # Manejo binario de LittleFS con protección por Mutex
    └── ...                # Implementación de sensores y periféricos
```

---

## 📍 Mapeo de Pines (Hardware Pinout)

Configuración de pines definida en `include/Config.h`:

| Periférico / Módulo | Protocolo / Interfaz | Pin ESP32 | Parámetros Técnicos |
| :--- | :--- | :--- | :--- |
| **Sensor de pH** | Analógico (ADC) | `GPIO 34` | Divisor resistivo $R_1=10\text{ k}\Omega$, $R_2=20\text{ k}\Omega$. Pendiente: $-5.70$, Offset: $21.34$. |
| **Sensor Temp. (DS18B20)** | Digital OneWire | `GPIO 4` | Lectura de temperatura en grados Celsius ($^\circ\text{C}$). |
| **Oxígeno Disuelto (OD)** | Analógico (ADC) | `GPIO 35` | Relación de conversión: $0\text{--}3.3\text{ V} \rightarrow 0\text{--}20.0\text{ ppm}$. |
| **GPS NEO-6M** | UART2 Hardware | `RX: GPIO 25`<br>`TX: GPIO 26` | Velocidad: $9600\text{ baud}$. Validación con ventana máxima de $5000\text{ ms}$. |
| **RTC DS1302** | 3-Wire Bus | `CLK: GPIO 21`<br>`DAT: GPIO 22`<br>`RST: GPIO 23` | Fecha y hora de respaldo para timestamping. |
| **Turbidez (Modbus RTU)** | UART1 RS485 | `RX: GPIO 19`<br>`TX: GPIO 18` | Velocidad: $9600\text{ baud}$, ID Esclavo: $1$, Registro: `0x0000`, Escalado: $/10.0$. |
| **Puerto Consola Debug** | UART0 USB | `RX: GPIO 3`<br>`TX: GPIO 1` | Velocidad: $115200\text{ baud}$. |

---

### 🕒 Sincronización Temporal (RTC DS1302)

El módulo `RTCSensor` gestiona el reloj en tiempo real **DS1302** mediante comunicación serial síncrona de 3 hilos (`ThreeWire`), garantizando marcas de tiempo consistentes incluso en ausencia de señal GPS o conectividad de red.

* **Interfaz y Configuración:** Opera sobre los pines definidos en `Config.h` (`PIN_RTC_DAT`, `PIN_RTC_CLK`, `PIN_RTC_RST`), deshabilitando la protección contra escritura al arrancar (`bInitRtc()`).
* **Auto-inicialización y Recuperación:** Verifica la integridad del registro temporal (`IsDateTimeValid()`). Si el reloj perdió respaldo de batería o no está corriendo, se inicializa automáticamente con la marca de tiempo de compilación del firmware (`__DATE__`, `__TIME__`) y activa el oscilador.
* **Estándar ISO 8601:** Expone la fecha y hora local de Colombia en formato estandarizado `YYYY-MM-DDTHH:MM:SS-05:00` (`UTC-5`) mediante `bGetRtcDateTime()`, validando previamente la capacidad del búfer de destino (`>= 26` bytes) para prevenir desbordamientos de memoria.

### 💾 Resiliencia y Almacenamiento Offline (*Store-and-Forward*)

El módulo `Storage` utiliza la memoria Flash interna del **ESP32-S3** formateada mediante **LittleFS**, eliminando la necesidad de pines adicionales de hardware o tarjetas MicroSD externas propensas a fallos mecánicos y corrosión en entornos fluviales.

* **Thread-Safety:** Las operaciones concurrentes de lectura y escritura entre tareas están protegidas contra condiciones de carrera mediante un semáforo Mutex de FreeRTOS (`g_xStorageMutex`).
* **Formato Binario Empaquetado:** Las mediciones se persisten serializando directamente la estructura binaria `Measurement` (24 bytes) en el archivo `/pending_measurements.bin`, optimizando el espacio en Flash y el tiempo de escritura.
* **Capacidad de Retención:** Soporta hasta **5,000 registros locales** sin conexión (`MAX_OFFLINE_RECORDS`), garantizando continuidad operativa ante caídas del enlace inalámbrico.
* **Retransmisión por Lotes (*Drain Queue*):** Al restablecerse la conectividad (`bIsTransmissionConnected() == true`), el sistema transmite en tiempo real la lectura actual y despacha de forma paulatina hasta **3 registros históricos pendientes por ciclo** mediante `u8ProcessOfflineQueue(3)`, empleando un archivo temporal (`/temp_queue.bin`) para reorganizar la cola de forma atómica sin bloquear el bus SPI ni saturar el canal LoRa.

---

## 📋 Estructura de Datos (`Measurement.h`)

```cpp
struct Measurement {
    float fPh;                   // Valor de pH
    float fTemperatureC;         // Temperatura en Celsius (NAN si es inválida)
    float fTurbidityNtu;         // Turbidez en NTU (NAN si es inválida)
    float fOxygenPpm;            // Oxígeno Disuelto en ppm
    double dLatitude;            // Latitud GPS en grados decimales
    double dLongitude;           // Longitud GPS en grados decimales
    bool bIsTemperatureValid;    // Indicador de validez de temperatura
    bool bIsTurbidityValid;      // Indicador de validez de turbidez
    bool bIsGpsValid;            // Indicador de validez de coordenadas GPS
    bool bIsDateTimeValid;       // Indicador de validez de fecha/hora RTC
    char acDateTime[32];         // Cadena formateada de fecha y hora
};
```

---

## ⚠️ Requisitos Técnicos y Precauciones de Hardware

1. **Placa Base:** Confirmar que la tarjeta coincida con el pinout de **DOIT ESP32 DEVKIT V1 (30 pines)**.
2. **Límite de Voltaje ADC:** Los pines analógicos `GPIO 34` y `GPIO 35` no deben recibir tensiones superiores a $3.3\text{ V}$.
3. **Masa Común:** Todos los circuitos, sensores y transceptores externos deben compartir la misma línea de referencia ($\text{GND}$).
4. **Adaptación de Niveles RS485:** Si se utiliza un módulo MAX485 alimentado a $5\text{ V}$, se deben adaptar las líneas lógicas de recepción hacia el ESP32 a $3.3\text{ V}$.

---

## 🚀 Compilación y Despliegue

1. Abrir la carpeta del proyecto en **VS Code** con la extensión **PlatformIO** instalada.
2. Conectar la placa ESP32 mediante cable USB.
3. Compilar el proyecto ejecutando la tarea **Build** (`Ctrl+Alt+B` o ícono `✓`).
4. Cargar el firmware a la tarjeta ejecutando la tarea **Upload** (`Ctrl+Alt+U` o ícono `→`).
5. Abrir el **Monitor Serial** a $115200\text{ baud}$ para visualizar las trazas de depuración de sensores y estado de transmisión.
