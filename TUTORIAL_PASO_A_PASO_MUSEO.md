# Tutorial paso a paso — Museo distribuido (muy simple)

Esta guía es **adicional** a `GUIA_MUSEO_DISTRIBUIDO.md`. Aquí vas **de cero**: qué cables poner **dónde**, cómo arrancar el servidor, cómo registrar el JSON del IoT Agent y cómo orientarte con **FIWARE → Grafana**.

---

## Antes que nada: qué tienes montado mentalmente

- **Placa 1**: mide temperatura/humedad y lo manda por Wi‑Fi/MQTT a FIWARE.  
- **Placa 2**: mide “golpes”/vibración (acelerómetro) y lo manda por MQTT.  
- **Placa 3**: es la que **ve** NFC + **enciende LEDs y zumbador**, tiene la **web del PIN**, y cuando está **ARMADA** si la 1 o la 2 avisan por MQTT, también **salta la alarma**.

Las tres están en tu **Wi‑Fi de casa/clase**. El ordenador donde corre Docker es el que tiene la **IP** que pondrás como `MQTT_SERVER` en **`museo/config_comun.h`** (único sitio).

---

## 1. Lista de cosas que necesitas

| Qué | Para qué |
|-----|----------|
| 3 placas ESP32 | Una por proyecto (clima / vibración / principal) |
| Módulo BME280 | Solo en la **Placa 1** |
| Módulo ADXL343 | Solo en la **Placa 2** |
| Módulo PN532 NFC (modo **I²C**) | Solo en la **Placa 3** |
| 2 LEDs (rojo y verde) + 2 resistencias ~220 Ω | Solo **Placa 3** |
| Zumbador **pasivo** + (opcional) transistor/resistencias según montaje del profesorado | Solo **Placa 3** |
| Cables Dupont | Unir cada sensor a la ESP32 |
| Fuente/USB estable | Una por placa cuando pruebas; en definitiva cada una puede ir con su USB |

**IMPORTANTE:**

- Une siempre **GND común**: GND del sensor con **GND del ESP32**.  
- Alimentación de sensores habitualmente **3,3 V** del ESP32 (no 5 V si el módulo no lo admite).  
- LEDs: **gpio → resistencia → ánodo LED** → cátodo a GND es un esquema típico; si no te enciende al revés, invierte patas o gpio y verifica valor `HIGH`.

---

## 2. Pines que usa TU código (`config.h`) — tabla “¿dónde enchufo?”

En las **tres** placas los buses I²C están en:

| Función ESP32 | GPIO | Se conecta a… |
|----------------|------|----------------|
| SDA | **21** | Pin **SDA** del sensor (BME280, ADXL343, PN532) |
| SCL | **22** | Pin **SCL** del sensor |
| 3V3 | 3.3 V | Pin **VCC** del sensor (si no lleva regulador para 5 V) |
| GND | GND | Pin **GND** del sensor |

### Placa 1 — solo clima (`museo/Placa1_Clima/`)

Enchufa el **BME280** así:

```
BME280 VCC → ESP32 3V3
BME280 GND → ESP32 GND
BME280 SDA → ESP32 GPIO 21
BME280 SCL → ESP32 GPIO 22
```

Si el BME280 no responde, en `config.h` tu código usa dirección **`0x77`**; algunos módulos vienen en **`0x76`**. Cambia solo esa línea si hace falta.

### Placa 2 — solo vibración (`museo/Placa2_Vibracion/`)

Enchufa el **ADXL343**:

```
ADXL343 VCC → ESP32 3V3
ADXL343 GND → ESP32 GND
ADXL343 SDA → ESP32 GPIO 21
ADXL343 SCL → ESP32 GPIO 22
```

Dirección I²C típica en el código: **`0x53`**.

### Placa 3 — principal (`museo/Placa3_Principal/`)

**NFC PN532 en I²C:**

```
PN532 VCC → ESP32 3V3
PN532 GND → ESP32 GND
PN532 SDA → ESP32 GPIO 21
PN532 SCL → ESP32 GPIO 22
```

Asegura el **DIP/modo del breakout** del PN532 en **I²C** (no SPI), según el manual del hardware.

**LEDs y zumbador (solo Placa 3):**

| Señal en código | GPIO | ¿Qué es? |
|-----------------|------|-----------|
| `PIN_LED_VERDE` | **26** | LED verde (+ resistencia) |
| `PIN_LED_ROJO` | **27** | LED rojo (+ resistencia) |
| `PIN_ZUMBADOR` | **32** | Terminal del zumbador **pasivo** (el otro al GND) |

Si algún breakout del PN532 en tu aula tiene otra dirección I²C (`0x24` es habitual), revisa jumper o documentación; el sketch original asumía un bus sano usando un “test” típico de I²C.

---

## 3. Orden recomendado (para no marearte)

### A) Primero el PC (servidor)

1. Instala **Docker Desktop** si aún no lo tienes y que esté arrancando.  
2. Abre una terminal en la carpeta del proyecto **`servidor/`**.  
3. Ejecuta:

```bash
docker compose up -d
```

(Repite con `docker-compose` si esa es la orden que tienes instalada.)

4. Espera un minuto hasta que Orion, MQTT y el IoT Agent levantan.

### B) Registrar el servicio FIWARE y los 3 “aparatos” (JSON ya hecho por ti)

En **`servidor/`** tienes:

- `service_museo.json` — define **`museo-key`** para el proyecto.  
- `devices_3_obras.json` — define los **3 dispositivos** y cómo Orion nombrará sus datos.

En Windows, **doble clic** o desde `cmd`:

```batch
cd ruta\completa\a\servidor
registrar_3_dispositivos.bat
```

Si sale un error de “duplicado” porque ya lo habías corrido otra vez, no te asustes: en clase a veces hay que borrar registros viejos o limpiar Mongo (pregunta al profesor si hace falta).

### C) Averigua la IP del PC en la red Wi‑Fi

En Windows: `ipconfig` y mira la **IPv4** de tu Wi‑Fi (ejemplo `192.168.1.40`).

Esa IP y Wi‑Fi pondrás **solo en un archivo**:

**`museo/config_comun.h`**

Ahí están `MQTT_SERVER`, `WIFI_SSID`, `WIFI_PASSWORD` y `MUSEO_MQTT_APIKEY`. Las tres placas lo usan mediante `#include "../config_comun.h"` desde su carpeta (`Placa1_Clima/config.h`, etc.), así **no se te olvida** cambiarla en alguna ESP el día D.

**Nunca uses `localhost` en el ESP32**: “localhost” sería la propia ESP32, no tu PC.

### D) Sube el programa a cada ESP32 (una placa a la vez)

1. Abre `Placa1_Clima.ino` → sube a la ESP que solo lleva BME280.  
2. Abre `Placa2_Vibracion.ino` → sube a la ESP que solo lleva ADXL343.  
3. Abre `Placa3_Principal.ino` → sube a la ESP con NFC + LEDs + zumbador.

Abre el **Monitor serie** a **115200 baudios** y comprueba que:

- Conecta Wi‑Fi.  
- MQTT “OK” (en la 3 verás líneas de suscripción a los topics de clima y vibración).

---

## 4. Cómo probar el sistema “de verdad”

### Prueba mínima de datos en FIWARE (Orion)

En el PC (con Docker arriba):

```text
http://localhost:1026/v2/entities?options=keyValues
```

Con cabeceras (Postman, Thunder Client, o `curl`):

- `fiware-service: museo`  
- `fiware-servicepath: /`

Deberías ver entidades parecidas a:

- `MuseoClima001`  
- `MuseoVibracion001`  
- `MuseoPrincipal001`  

(Son los `entity_name` del archivo `devices_3_obras.json`.)

### Prueba de la Placa 3 (NFC + PIN + armado)

1. Con el monitor serie abierto, mira la IP que imprime la Placa 3 (ej. `192.168.1.55`).  
2. En el móvil o PC **en la misma Wi‑Fi**, abre el navegador: `http://192.168.1.55`  
3. Pasa una tarjeta **autorizada** (UID en `config.h` de la Placa 3).  
4. Introduce el PIN por defecto del código: **`1234`** (cámbialo en `config.h` si quieres).  
5. La placa debería pasar a **ARMADO** (LED rojo fijo en el diseño del código).

### Prueba de alarma remota (lo que pide el proyecto “distribuido”)

Con la Placa 3 **ARMADA**:

- **Vibración**: mueve o golpea suavemente el módulo ADXL de la Placa 2 hasta superar el umbral (o baja el umbral en `config.h` para pruebas).  
- **Clima**: sube temperatura/humedad del entorno o baja los umbrales en la Placa 1 para forzar `alertaclima: true`.

La Placa 3 debe saltar a **alarma** (LED + zumbador) y publicar en FIWARE un **estado** tipo alarma con **tipo** distinto según venga de clima o vibración.

---

## 5. El JSON (explicado sin misterio)

### 5.1 Lo que mandan las ESP32 por MQTT (medidas)

El IoT Agent espera **claves** que coinciden con `object_id` del registro. Resumen:

**Placa 1 → topic** `/json/museo-key/esp32-clima/attrs`  
**JSON típico:**

```json
{
  "temperatura": 23.4,
  "humedad": 55.2,
  "presion": 1013.2,
  "alertaclima": false
}
```

**Placa 2 → topic** `/json/museo-key/esp32-vib/attrs`

```json
{
  "delta": 0.15,
  "alarmavibracion": false
}
```

**Placa 3 → topic** `/json/museo-key/esp32-main/attrs`

```json
{
  "estado": "armado",
  "tipo": ""
}
```

Si hay alarma remota, `estado` puede ser `"alarma"` y `tipo` algo como `"vibracion-remota"` o `"clima-remoto"`.

### 5.2 El JSON de registro de dispositivos (no lo escribes a mano cada vez)

El archivo `servidor/devices_3_obras.json` le dice al IoT Agent:

- Cómo se llaman los **device_id** (`esp32-clima`, `esp32-vib`, `esp32-main`).  
- Cómo se llaman las **entidades** en Orion (`MuseoClima001`, etc.).  
- Qué **campos** tendrá cada una (`temperatura`, `delta`, `estado`, …).

La regla de oro: **lo que publica el sketch tiene que usar las mismas claves** que los `object_id` de ese JSON.

---

## 6. Grafana — qué hay y cómo entrar

### 6.1 Entrar a Grafana

En `docker-compose` la contraseña de admin está fijada como:

- Usuario: **`admin`**  
- Contraseña: **`museo1234`**

Abre en el navegador del PC:

```text
http://localhost:3000
```

### 6.2 A qué debes tener cuidado (importante para no frustrarte)

Con **solo** Orion + Grafana **no aparece mágica** una gráfica “histórica” detallada: Orion guarda **el último estado** que le llegó de cada sensor, pero **no es una base de datos de series temporales** como tal.

Para gráficas pro de evolución en el tiempo, las prácticas serious usan addons tipo **QuantumLeap + BD de series** o herramientas similares. **Tu `docker-compose` actual no lleva ese trozo.**

### 6.3 Qué puedes hacer ya en Grafana (opción práctica de laboratorio)

**Objetivo sencillo:** mostrar en un panel números que se **actualicen cada pocos segundos** leyendo **Orion** con una petición HTTP.

Pasos orientativos (pueden variar una captura entre versiones de Grafana):

1. En Grafana → **Connections** → **Data sources** → **Add**.  
2. Si puedes instalar el plugin gratis **Infinity** (comprueba en Plug-ins de Grafana con permisos internet), créalo como orígen JSON/REST.  
3. URL ejemplo de consulta Orion (dentro del **mismo Docker network** Grafana puede llamar por nombre de servicio):

   ```text
   http://orion:1026/v2/entities/MuseoClima001?options=keyValues
   ```

4. Añade **cabeceras HTTP**:

   ```text
   fiware-service: museo
   fiware-servicepath: /
   ```

5. Configura refresco cada **5 s**–**10 s**.

En Orion la respuesta trae objetos/atributos; en el panel tienes que apuntar al campo donde está `temperatura`/`humedad` según el JSON que devuelva la entidad (`keyValues` lo simplifica).

Si no tienes tiempo de plugin: **vale totalmente como entrega demostrar los datos por Orion** (`curl`/navegador) y Grafana como “hueco preparado”; para el proyecto de clase suele bastar una captura Orion + opcional panel simple como arriba.

---

## 7. Lista de errores típicos (checklist rápido)

| Síntoma | Mira aquí primero |
|--------|---------------------|
| No hay entidades Orion | ¿Corriste `registrar_3_dispositivos.bat` sin error? ¿IoT Agent levantado? |
| Orion vacío tras minutos | ¿Las ESP están en Wi‑Fi? ¿`MQTT_SERVER` correcto en **`museo/config_comun.h`? |
| Placa 3 no reacciona a remoto | ¿Estaba **ARMADA**? ¿Mosquitto recibe publishes? ¿Firewall corta puerto **1883**? |
| BME280 no arranca | Prueba cambiar **`BME280_I2C_ADDR`** entre `0x77` y `0x76`. |
| Dos ESP con mismo client MQTT | Cada uno ya tiene **`MQTT_CLIENT_ID` distinto** en su `config.h`; no clones el mismo archivo en dos placas cambiándolo igual. |

---

## 8. Resumen ultracorto (memoria de pez)

1. Cablea bien **3V3 / GND / SDA21 / SCL22** en cada sensor.  
2. Placa 3: LED **26/27**, zumbador **32**, PN532 igual I²C.  
3. `docker compose up -d` en **`servidor/`**.  
4. `registrar_3_dispositivos.bat`.  
5. Pon **`MQTT_SERVER`** con la IPv4 **real del PC**.  
6. Subes **3 sketches** distintos a **3 ESP32**.  
7. Orion mira datos; Grafana entras **`admin / museo1234`** y necesitas datasource REST/plugin para ver números si quieres panel.

¿Dudas técnicas de FIWARE nivel avanzado? Usa también `GUIA_MUSEO_DISTRIBUIDO.md`.
