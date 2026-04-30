# Guía rápida — Museo distribuido (3× ESP32 + FIWARE)

Este documento resume cómo trabajar con la carpeta **`museo`** (tres proyectos Arduino) y **`servidor`** (Docker + registro IoT Agent) tras partir el monolito original. En Windows el explorador puede mostrar los nombres como `MUSEO` / `SERVIDOR`; es la misma ruta (no distingue mayúsculas).

---

## 1. Estructura del proyecto

| Ruta | Contenido |
|------|-----------|
| `museo/Placa1_Clima/` | BME280 → publica temperatura/humedad/presión/alertaclima por MQTT |
| `museo/Placa2_Vibracion/` | ADXL343 → calcula Δ y publica delta/alarmavibracion |
| `museo/Placa3_Principal/` | NFC + LEDs + zumbador + web PIN (2FA) + FIWARE estado + escucha MQTT de Placa 1 y 2 |
| `servidor/` | `docker-compose.yml`, `mosquitto.conf`, scripts `registrar_3_dispositivos.*` y payloads JSON |

Todas las placas **comparten** la API Key de broker FIWARE **`museo-key`**.

---

## 2. Librerías en Arduino IDE (por placa)

### Placa 1 — Clima

- **Adafruit BME280 Library** y **Adafruit Unified Sensor**
- **PubSubClient**, **ArduinoJson**
- Soporte ESP32 (paquete de placas oficial Espressif)

### Placa 2 — Vibración

- **Adafruit ADXL343** + **Adafruit Unified Sensor**
- **PubSubClient**, **ArduinoJson**, core ESP32

### Placa 3 — Principal

- **Adafruit PN532** (uso de `PN532_I2C` + `PN532`)
- **PubSubClient**, **ArduinoJson**, **WiFi**, **WebServer** (normalmente viene con ESP32)

En *Herramientas → Placa* elige tu modelo (**ESP32 Dev Module**, etc.). Ajusta el **puerto COM** antes de cargar cada sketch distinto.

---

## 3. Compilar y subir en Arduino IDE

1. Copia cada carpeta bajo tu *sketchbook* (por ejemplo `Documents/Arduino/`) si movés el proyecto, o ábrelas directamente con **Archivo → Abrir** el `.ino` correspondiente:

   - `Placa1_Clima.ino`
   - `Placa2_Vibracion.ino`
   - `Placa3_Principal.ino`

2. **Cable USB** único por carga física:

   | Placa física | Sketch `.ino` | Hardware en esa PCB |
   |--------------|---------------|----------------------|
   | Solo BME280  | Placa 1       | Solo sensor clima por I²C |
   | Solo ADXL343 | Placa 2       | Solo acelerómetro |
   | NFC + LEDs + buzzer | Placa 3 | PN532 + dos LEDs + buzzer |

3. **Red compartida:** editá **`museo/config_comun.h`** una sola vez (Wi-Fi, IP `MQTT_SERVER`, `MUSEO_MQTT_APIKEY`). Las tres placas lo incluyen desde su `config.h`. En **`museo/Placa3_Principal/config.h`** siguen los **UID** NFC y los GPIO específicos de la principal.

4. Pulsa **Subir**. Repite cambiando de placa física cuando toque.

---

## 4. Lógica de la Placa 3 frente al MQTT remoto

- Publica estado del museo en:  
  `/json/museo-key/esp32-main/attrs`
- Se suscribe a:
  - `/json/museo-key/esp32-clima/attrs` — campo booleano **`alertaclima`** (entre otros)
  - `/json/museo-key/esp32-vib/attrs` — campo booleano **`alarmavibracion`**

Si el estado local es **`ARMADO`** y llega cualquiera de esas alarmas verdaderas, la Placa 3:

1. Cambia al estado físico **`ALARMA`** (LED rojo + patrón de zumbador)
2. Publica en Orion vía FIWARE **`estado`** = `"alarma"` con **`tipo`** distinguiendo `'clima-remoto'` vs `'vibracion-remota'`

Las **frecuencias del buzzer** (armado, alarma NFC, PIN, tiempo de espera, etc.) están **solo** en `Placa3_Principal.ino`, como pidió la práctica.

---

## 5. Servidor FIWARE — Docker Compose

Abre terminal en **`servidor/`** y levantá la pila:

```bash
docker compose up -d
```

(Si tu instalación sólo tiene `docker-compose`, usa `docker-compose up -d`.)

Puertos exponidos típicos:

- **4041**: IoT Agent JSON
- **1026**: Orion Context Broker
- **1883**: Mosquitto MQTT
- **27017**, **3000**: MongoDB y Grafana (según uso)

Cuando tus ESP32 están en la misma red que el ordenador servidor, configurá **`MQTT_SERVER`** del `config.h` con esa IP (**no uses `localhost` desde el ESP**).

---

## 6. Registro automático en el IoT Agent

Con los contenedores en marcha, desde **`servidor/`**:

### Windows (`cmd`)

```batch
registrar_3_dispositivos.bat
```

Usa **`curl.exe`** y los archivos **`service_museo.json`** y **`devices_3_obras.json`**.

### Linux / macOS / WSL

```bash
chmod +x registrar_3_dispositivos.sh
./registrar_3_dispositivos.sh
```

Esto crea/actualiza el servicio **`museo-key`** (`ObraDeArte`) y da de alta **`esp32-clima`**, **`esp32-vib`** y **`esp32-main`** con los atributos esperados por el código.

Si ejecutás el script cuando el servicio ya existía y el Agent devolviera error por duplicado, podés vaciar registros mediante la API REST del Agent o usando una base Mongo limpia (consulta docs FIWARE antes en entorno de clase).

Ejemplo rápido de inspección en Orion:

```bash
curl -s "http://localhost:1026/v2/entities?options=keyValues" \
  -H "fiware-service: museo" -H "fiware-servicepath: /"
```

---

## 7. Comprobaciones si algo «no ve» datos en FIWARE

1. **MQTT** visible con `mosquitto_sub` desde el servidor: existe tráfico en `/json/museo-key/...`.
2. **Dispositivos** registrados (**device_id exacto**) y **object_id** en JSON coincidentes con `devices_3_obras.json`.
3. **Firewall** de Windows no bloquea `1883` desde la LAN.
4. Cada ESP usa un **`MQTT_CLIENT_ID` distinto** (ya distinguidos en los tres `config.h`).

---

## 8. Orden recomendado de puesta en marcha

1. Docker (`servidor/`)
2. Ejecutar **registro** (`registrar_3_dispositivos.*`)
3. Encender Placa 1 y 2 (telemetría continua)
4. Encender Placa 3 — armar con NFC + PIN y probar vibración real o subir umbral de prueba en Placa 2 / climatizar entorno en Placa 1

---

*Fin de la guía. Ajusta umbrales y tiempos en cada `config.h` según tu sala de exposición.*
