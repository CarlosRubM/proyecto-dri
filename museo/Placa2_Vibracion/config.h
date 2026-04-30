// ═══════════════════════════════════════════════════════════════════════════
// config.h — PLACA 2: SOLO VIBRACIÓN (ADXL343)
// ═══════════════════════════════════════════════════════════════════════════
// Wi-Fi y broker: ../config_comun.h
// ═══════════════════════════════════════════════════════════════════════════

#ifndef CONFIG_PLACA2_VIBRACION_H
#define CONFIG_PLACA2_VIBRACION_H

#include "../config_comun.h"

#define MQTT_CLIENT_ID  "museo_esp32_placa2_vibracion"

#define TOPIC_PUBLISH_ATTRS "/json/" MUSEO_MQTT_APIKEY "/esp32-vib/attrs"

#define PIN_I2C_SDA     21
#define PIN_I2C_SCL     22
#define I2C_TIMEOUT_MS  3000

#define UMBRAL_VIBRACION       2.5f
#define INTERVALO_MUESTREO_MS  200UL
#define WDT_TIMEOUT_MS         30000UL
#define ADXL343_I2C_ADDR       0x53

#endif
