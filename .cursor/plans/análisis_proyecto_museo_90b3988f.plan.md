---
name: Análisis proyecto Museo
overview: "El proyecto está bien orientado para la práctica: separación física por sensores, topics IoTA-JSON alineados con el registro en `servidor/devices_3_obras.json`, y Placa 3 cumple NFC+2FA+alarma MQTT solo en ARMADO. Hay matices (PN532/I²C `0x24`, seguridad PIN, Grafana sin histórico) y mejoras opcionales de mantenibilidad y red."
todos:
  - id: opcional-docs
    content: "Documentar límites: PIN HTTP, Grafana sin serie temporal, política sólo ARMADO"
    status: pending
  - id: opcional-mqtt-placa2
    content: Valorar menos publicaciones MQTT (edge alarm) o backoff reconexiones
    status: pending
  - id: opcional-config-unico
    content: Unificar credenciales/MQTT en un config compartido o script de sincronización
    status: pending
isProject: false
---

# Análisis del proyecto Museo distribuido

## ¿Se está haciendo bien respecto al enunciado?

Sí, en lo esencial el diseño cumple:

- **Tres placas ESP32**, API key MQTT compartida `**museo-key**`, `**device_id**` coherentes con FIWARE (`**esp32-clima**`, `**esp32-vib**`, `**esp32-main**`) según `[servidor/devices_3_obras.json](servidor/devices_3_obras.json)`.
- **Placas 1 y 2 solo publican** medidas/alarmas hacia MQTT (sin LEDs/buzzer ni NFC).
- **Placa 3** concentra **NFC, LEDs, zumbador, WebServer 2FA** y publica `**estado`/`tipo**` en el topic principal; en `[museo/Placa3_Principal/Placa3_Principal.ino](museo/Placa3_Principal/Placa3_Principal.ino)` el `**mqttCallback**` se suscribe a los mismos paths que usa el IoTA-JSON (`**/json/museo-key/.../attrs**`) y usa las claves que el agente espera (`**alertaclima**`, `**alarmavibracion**`, `**delta**`), alineadas con los `**object_id**` del JSON de registro.
- **Las frecuencias del buzzer** están concentradas solo en Placa 3 (bloque `**FREQ_***` en ese `.ino`).

Flujo lógico (resumen):

```mermaid
flowchart LR
  P1[BME280_Placa1] -->|"MQTT attrs"| MQTT[Mosquitto]
  P2[ADXL343_Placa2] -->|"MQTT attrs"| MQTT
  MQTT --> Orion[IoT Agent y Orion]
  MQTT -->|"subscribe"| P3[ESP32_Placa3]
  P3 -->|"attrs esp32-main"| MQTT
```



## Fortalezas técnicas (bien pensado para una práctica)

- **MQTT buffer** aumentado antes de `**PubSubClient**` (512 B), razonable para JSON de telemetría.
- Watchdog activo en las placas (evita loops colgados).
- Placa 1 con **recuperación I²C** parcial ante fallos del BME280.
- Tras `**mqtt.connect()**`, Placa 3 **re-suscribe** explícitamente a los dos topics remotos (`**[conectarMQTT](museo/Placa3_Principal/Placa3_Principal.ino)**`), necesario porque sin eso tras una caída de sesión MQTT dejarían de llegar mensajes remotos.

## Punto donde conviene tener cuidado (no necesariamente “mal”, pero delicado)

**Detección I²C con dirección `0x24**` en `**leerNFC**` (`[Wire.beginTransmission(0x24)](museo/Placa3_Principal/Placa3_Principal.ino)`): coincide con breakout PN532 habitual en modo I²C, pero si tu hardware usa otro modo/dirección, habría que ajustarlo o sustituirlo por escaneo/constante única por placas PN532 menos ambigua. Es un punto típico de **fallos de laboratorio**, no del concepto distribuido.

## Posibles mejoras si quieres “cambiar” sin alterar la idea pedida por el profesor


| Área                         | Qué mejoraría                                                                                                                                                                                                                                                                    | ¿Obligatorio?             |
| ---------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------- |
| **Mantenibilidad**           | Hoy tienes `**WIFI_SSID`, `MQTT_SERVER`, etc.** duplicados en tres `[config.h](museo/Placa1_Clima/config.h)`. Un solo archivo compartido o generación desde un CSV reduce errores típicos “la placa 2 no llega porque olvidaste la IP”.                                          | No                        |
| **Red MQTT**                 | Placa 2 publica muy frecuentemente (`**INTERVALO_MUESTREO_MS` 200**). Para FIWARE/Chiringuito de clase suele estar bien; para estabilidad y colas MQTT podéis **publicar en cambio de alarma** o bajar Hz en reposo                                                              | Opcional                  |
| **Fiabilidad MQTT**          | **QoS 1** solo en mensajes críticos, ** backoff** exponencial entre reconexiones, **LWT/heartbeat** de sensores remotos (“silencio” vs “offline”) — mejora percepción de fallos sin tocar Orion                                                                                  | Opcional                  |
| **Temática “museo”**         | `**mqttCallback**` sólo arma alarma si `**ARMADO**` (consistente con el monolito que solo vigilaba/alarmaba en ese contexto). Si el objetivo fuera vigilancia 24×7 de clima, habría que **explicitar ese requisito** y cambiar la condición.                                     | Producto/decisión docente |
| **Seguridad (real)**         | PIN por **HTTP claro**, sin TLS; Wi-Fi compartido. Correcto como demo; malo para exposición abierta — documentar límites.                                                                                                                                                        | Esperable en clase        |
| **Observabilidad / Grafana** | Tu `[servidor/docker-compose.yml](servidor/docker-compose.yml)` levanta **Grafana** pero **sin motor de histórico** Orion (tipo QuantumLeap/STH); ver series en el tiempo requiere extensión. El tutorial ya aclara límites; no es defecto del ESP, es **gap de la pila FIWARE+. | Documentación             |


Detalle menor de pulido en Placa 3: `**FREQ_ALARMA_NFC**` está definida pero **no se usa para distinguir buzzing** NFC vs vibración en `**gestionarAlarma**` (siempre `**FREQ_ALARMA_VIB**`). No rompe funcionalidad; solo es **mezcla sonora**.

## Veredicto corto

- **¿Está bien hecho como proyecto de clase IoT + FIWARE con 3 placas?** **Sí**: la arquitectura y los nombres de topics/campos encajan con el patrón **IoTA-JSON**, el reparto sensor/actuador tiene sentido, y la Principal realmente **consume** lo que mandan las otras.
- **¿Se puede mejorar sin traicionar la consigna?** **Sí**, sobre todo reduciendo **duplicidad de configuración**, endureciendo **MQTT** donde importe y alineando expectativas de **historial Grafana** con lo que Orion ofrece “tal cual”.

Si en una siguiente iteración el profesor pide solo “mejor práctica comunicación entre ESP32 sin FIWARE como intermediario conceptual”, opciones habituales serían topics de aplicación separados (`**museo/...**` además del path `/json/museo-key/...`) o un mini **bridge**, pero eso ya es política pedagógica, no corrección técnica de lo actual.