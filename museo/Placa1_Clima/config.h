// ═══════════════════════════════════════════════════════════════════════════
// config.h — PLACA 1: SOLO SENSOR CLIMÁTICO (BME280)
// ═══════════════════════════════════════════════════════════════════════════
// Wi-Fi y broker: ver ../config_comun.h (un solo sitio para las 3 placas).
// ═══════════════════════════════════════════════════════════════════════════

#ifndef CONFIG_PLACA1_CLIMA_H
#define CONFIG_PLACA1_CLIMA_H

#include "../config_comun.h"

#define MQTT_CLIENT_ID  "museo_esp32_placa1_clima"

#define TOPIC_PUBLISH_ATTRS "/json/" MUSEO_MQTT_APIKEY "/esp32-clima/attrs"

#define PIN_I2C_SDA     21
#define PIN_I2C_SCL     22
#define I2C_TIMEOUT_MS  3000

#define UMBRAL_TEMPERATURA   25.0f
#define UMBRAL_HUMEDAD       70.0f
#define INTERVALO_PUBLICACION_MS  30000UL
#define BME280_I2C_ADDR   0x77

#define WDT_TIMEOUT_MS    30000UL

#endif
