// ═══════════════════════════════════════════════════════════════════════════
// config.h — PLACA 3: PRINCIPAL (NFC + LEDs + Zumbador + Web 2FA + MQTT)
// ═══════════════════════════════════════════════════════════════════════════
// Wi-Fi y broker: ../config_comun.h
// ═══════════════════════════════════════════════════════════════════════════

#ifndef CONFIG_PLACA3_PRINCIPAL_H
#define CONFIG_PLACA3_PRINCIPAL_H

#include "../config_comun.h"

#define MQTT_CLIENT_ID  "museo_esp32_placa3_principal"

#define TOPIC_PUBLISH_MAIN_ATTRS   "/json/" MUSEO_MQTT_APIKEY "/esp32-main/attrs"
#define TOPIC_SUBSCRIBE_CLIMA      "/json/" MUSEO_MQTT_APIKEY "/esp32-clima/attrs"
#define TOPIC_SUBSCRIBE_VIBRACION  "/json/" MUSEO_MQTT_APIKEY "/esp32-vib/attrs"

#define PIN_SEGURIDAD       "1234"
#define TIMEOUT_PIN_MS      30000UL

#define PIN_LED_VERDE   26
#define PIN_LED_ROJO    27
#define PIN_ZUMBADOR    32

#define PIN_I2C_SDA     21
#define PIN_I2C_SCL     22
#define I2C_TIMEOUT_MS  3000

#define PIN_SPI_CS      5
#define PIN_SPI_MOSI    23
#define PIN_SPI_MISO    19
#define PIN_SPI_SCK     18

#define WDT_TIMEOUT_MS  30000UL

uint8_t UID_GUARDIA[]   = {0xB2, 0x63, 0x2E, 0x1B};
uint8_t UID_GUARDIA_LEN = 4;
uint8_t UID_LLAVERO[]   = {0x01, 0x09, 0x3C, 0x27};
uint8_t UID_LLAVERO_LEN = 4;

#endif
