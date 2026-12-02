# Smart Kitchen — Sistema Distribuido de Monitoreo IoT (IC2)

## 1. Identificación
- **Asignatura:** Ingeniería en Computación 2 (IC2)
- **Trabajo:** Trabajo Práctico Final — Sistema de Monitoreo IoT para Cocina Industrial
- **Integrantes:** Enzo Arias, Federico Domínguez
- **Universidad:** Universidad Nacional de Rafaela (UNRaf)

---

## 2. Descripción del Proyecto
Sistema distribuido de adquisición, transporte y visualización en tiempo real de variables operativas de una cocina industrial. Tres nodos embebidos basados en **ESP32** adquieren mediciones físicas de tres áreas diferenciadas y las publican cada 5 segundos vía Wi-Fi y **MQTT** hacia un broker **Eclipse Mosquitto**:

- **Nodo 01 — Cocción:** Termopar Tipo K con módulo **MAX6675** (SPI) para temperatura de horno y sensor de gas **MQ-2** (ADC) para concentración de gas.
- **Nodo 02 — Frío:** Sonda sumergible **DS18B20** (1-Wire) para temperatura de cámara frigorífica y sensor magnético tipo *Reed Switch* (GPIO con `INPUT_PULLUP`) para estado de puerta.
- **Nodo 03 — Clima:** Sensor digital **DHT22** para temperatura y humedad ambiente de la cocina.

El proyecto incluye además un **simulador en Python** que replica fielmente el contrato MQTT y los casos de falla de los tres nodos sin requerir hardware físico, y una **interfaz web en Next.js** que consume los datos en vivo mediante MQTT sobre WebSockets.

---

## 3. Arquitectura

```text
[Sensores] -> [Nodos ESP32 / Simulador Python] --(MQTT TCP :1883)--> [Broker Mosquitto] --(MQTT WS :9001)--> [Dashboard Next.js]
```

| Capa | Componente | Responsabilidad |
| :--- | :--- | :--- |
| Física | MAX6675, MQ-2, DS18B20, Reed Switch, DHT22 | Medición de variables físicas |
| Edge / Emulación | ESP32-WROOM-32 / `Simulador/simulador.py` | Adquisición (SPI, 1-Wire, ADC, GPIO) y publicación MQTT cada 5 s |
| Mensajería | Eclipse Mosquitto (`docker-compose.yml` o VM Debian) | Enrutamiento de tópicos MQTT por TCP (`1883`) y WebSockets (`9001`) |
| Presentación | Dashboard Web (`Interfaz/`) | Suscripción reactiva a `proyecto/#` y visualización en tiempo real |

---

## 4. Stack y Dependencias

- **Broker:** `eclipse-mosquitto:2.0.20` (Docker)
- **Firmware (PlatformIO / Arduino sobre `esp32doit-devkit-v1`):**
  - `knolleary/PubSubClient @ 2.8`
  - `adafruit/MAX6675 library @ 1.1.2`
  - `milesburton/DallasTemperature @ 3.11.0`
  - `paulstoffregen/OneWire @ 2.3.7`
  - `adafruit/DHT sensor library @ 1.4.6`
  - `adafruit/Adafruit Unified Sensor @ 1.1.14`
- **Simulador:** Python 3.x + `paho-mqtt==2.1.0`
- **Interfaz Web:** Next.js `16.3.3`, React `19.0.0`, TypeScript `5.7.3`, `mqtt` `5.16.0`, Tailwind CSS `4.3.3`, `lucide-react` `1.16.0`

---

## 5. Estructura del Repositorio

```text
.
├── docker-compose.yml              # Levanta Eclipse Mosquitto (1883 TCP / 9001 WS)
├── mosquitto/
│   └── config/
│       └── mosquitto.conf          # Configuración de listeners TCP y WebSockets
├── Firmware/
│   ├── Coccion/                    # Nodo 01: MAX6675 (CLK=18, CS=5, DO=19) + MQ-2 (GPIO 32)
│   ├── Frio/                       # Nodo 02: DS18B20 (GPIO 27) + Puerta (GPIO 14)
│   └── Clima/                      # Nodo 03: DHT22 (GPIO 4)
├── Simulador/
│   ├── simulador.py                # Emulador MQTT de los 3 nodos (con modo --con-errores)
│   └── requirements.txt            # Dependencias fijadas (paho-mqtt==2.1.0)
├── Interfaz/
│   ├── app/                        # App Router de Next.js
│   ├── components/                 # Dashboard reactivo (monitoring-dashboard.tsx)
│   ├── .env.example                # Plantilla de URL WebSocket del broker
│   └── package.json                # Dependencias fijadas
└── docs/                           # Informe técnico en PDF
```

---

## 6. Contrato de Tópicos MQTT

Todos los mensajes se publican con **QoS 0** cada **5000 ms** en texto plano bajo el prefijo `proyecto/`. La interfaz web se suscribe a `proyecto/#`.

| Tópico | Publicador | Suscriptor | Formato / Unidad | Ejemplo | Comportamiento ante falla |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `proyecto/temperatura_industrial` | Nodo 01 (`Coccion`) / Simulador | Interfaz Web | Float 2 decimales (°C) | `185.75` | Si `NaN` o `<= 0.0`, se omite la publicación y se registra por Serial |
| `proyecto/gas` | Nodo 01 (`Coccion`) / Simulador | Interfaz Web | Entero `0`–`100` (%) | `12` | Promedia 10 muestras con piso de ruido (`GAS_NOISE_FLOOR = 10`) |
| `proyecto/temperatura_sumergible` | Nodo 02 (`Frio`) / Simulador | Interfaz Web | Float 2 decimales (°C) | `3.50` | Si la sonda DS18B20 está desconectada, publica `-127.00` |
| `proyecto/puerta` | Nodo 02 (`Frio`) / Simulador | Interfaz Web | `"Cerrada"` \| `"Abierta"` | `Cerrada` | `LOW` = `"Cerrada"`, `HIGH` = `"Abierta"` (`INPUT_PULLUP`) |
| `proyecto/temperatura` | Nodo 03 (`Clima`) / Simulador | Interfaz Web | Float 2 decimales (°C) | `24.50` | Si `NaN`, se omite la publicación de temperatura y humedad |
| `proyecto/humedad` | Nodo 03 (`Clima`) / Simulador | Interfaz Web | Float 2 decimales (%) | `55.20` | Si `NaN`, se omite la publicación de temperatura y humedad |

---

## 7. Instrucciones de Puesta en Marcha

### Paso 1: Levantar el Broker MQTT (Mosquitto)
Desde la raíz del repositorio:

```bash
docker compose up -d
```

Esto expone el broker en `localhost:1883` (TCP) y `localhost:9001` (WebSockets).

### Paso 2: Levantar la Interfaz Web
```bash
cd Interfaz
cp .env.example .env.local
npm install
npm run dev
```

Abrir [http://localhost:3000](http://localhost:3000) en el navegador.

### Paso 3: Ejecutar el Simulador (sin hardware físico)
En otra terminal, desde la raíz del repositorio:

```bash
cd Simulador
python -m venv .venv
# En Windows PowerShell: .venv\Scripts\Activate.ps1
# En Linux/macOS: source .venv/bin/activate
pip install -r requirements.txt
python simulador.py
```

Opciones útiles del simulador:
- `--broker <host>` / `--port <puerto>` (o variables de entorno `MQTT_BROKER` y `MQTT_PORT`, por defecto `127.0.0.1:1883`).
- `--con-errores`: inyecta fallas equivalentes al hardware real (`NaN` omitidos en Clima/Cocción, `-127.00` en DS18B20 y picos de gas).

### Paso 4: Compilar y Flashear el Firmware (opcional con hardware real)
Cada nodo es un proyecto PlatformIO independiente (`Firmware/Coccion`, `Firmware/Frio`, `Firmware/Clima`). Para cada nodo:

1. Si es necesario, ajustar `ssid`, `password` y `mqtt_server` en `src/main.cpp` según tu red local.
2. Compilar y subir con PlatformIO:
   ```bash
   cd Firmware/Coccion
   pio run
   pio run -t upload
   ```

---

## 8. Placeholders de Credenciales y Configuración
- **`Interfaz/.env.example`**: define `NEXT_PUBLIC_MQTT_URL=ws://localhost:9001`. Copiar a `Interfaz/.env.local` antes de iniciar el dashboard.

Los archivos `.env.local` no se versionan en el repositorio (protegidos por `.gitignore`).

---

## 9. Limitaciones Conocidas
- **Sin TLS ni autenticación en Mosquitto:** La configuración actual usa `allow_anonymous true` sobre red local; en un despliegue productivo debe habilitarse autenticación usuario/contraseña y cifrado TLS/WSS.
- **Monitoreo de solo lectura:** En esta etapa (IC2) los nodos solo publican telemetría; el control bidireccional de actuadores y la persistencia histórica en base de datos quedan proyectados para IC3.
- **Sin tópico dedicado de estado/LWT:** Los errores de `MAX6675` y `DHT22` omiten la publicación y se informan por puerto serie; el `DS18B20` desconectado se identifica por el valor `-127.00`.
