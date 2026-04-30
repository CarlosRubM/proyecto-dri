/*
 * ═══════════════════════════════════════════════════════════════════════════
 * Placa1_Clima.ino — Museo distribuido: SOLO ESTACIÓN CLIMÁTICA (BME280)
 * ═══════════════════════════════════════════════════════════════════════════
 *
 * Rol: leer temperatura, humedad y presión; publicar JSON en FIWARE vía MQTT.
 * NO incluye LEDs, zumbador, NFC ni acelerómetro.
 *
 * Payload JSON (claves = object_id del IoT Agent):
 *   {"temperatura":…,"humedad":…,"presion":…,"alertaclima":true|false}
 *
 * Librerías Arduino (Gestor de librerías):
 *   - Adafruit BME280 Library
 *   - Adafruit Unified Sensor
 *   - PubSubClient
 *   - ArduinoJson
 *   - WiFi (incluida en el core ESP32)
 * ═══════════════════════════════════════════════════════════════════════════
 */

#include <Wire.h>
#include <WiFi.h>

/* PubSubClient: sube el tamaño del buffer (>128 B) si el JSON de clima no cabe */
#define MQTT_MAX_PACKET_SIZE 512
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Adafruit_BME280.h>
#include <esp_task_wdt.h>
#include "config.h"

// ── Objetos globales ───────────────────────────────────────────────────────
Adafruit_BME280 bme;
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

StaticJsonDocument<256> jsonDoc;
char jsonBuffer[256];

unsigned long ultimaPublicacion = 0;

// ── Prototipos ────────────────────────────────────────────────────────────────
void conectarWiFi();
bool conectarMQTT();
void publicarClima();
bool reiniciarI2C();

// ═══════════════════════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println(F("=== MUSEO — Placa 1 CLIMA (BME280) ==="));

  // I2C + BME280
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setTimeOut(I2C_TIMEOUT_MS);
  delay(150);

  bool ok = false;
  for (int i = 0; i < 5 && !ok; i++) {
    ok = bme.begin(BME280_I2C_ADDR);
    if (!ok) {
      Serial.println(F("[BME280] Reintentando inicialización…"));
      delay(400);
    }
  }
  if (!ok) {
    Serial.println(F("[ERROR] BME280 no encontrado. Revisa alimentación e I2C."));
    while (true) delay(1000); // Sin sensor no tiene sentido continuar
  }
  Serial.println(F("[OK] BME280 listo"));

  conectarWiFi();
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  while (!conectarMQTT()) {
    Serial.println(F("[MQTT] Reintento en 3 s…"));
    delay(3000);
  }

  // Watchdog
  esp_task_wdt_config_t wdt_cfg = {
    .timeout_ms     = static_cast<uint32_t>(WDT_TIMEOUT_MS),
    .idle_core_mask = 0,
    .trigger_panic  = true
  };
  esp_task_wdt_reconfigure(&wdt_cfg);
  esp_task_wdt_add(NULL);

  Serial.println(F("Loop principal activo."));
}

// ═══════════════════════════════════════════════════════════════════════════
void loop() {
  esp_task_wdt_reset();

  if (WiFi.status() != WL_CONNECTED) {
    conectarWiFi();
  }

  if (!mqtt.connected()) {
    if (!conectarMQTT()) {
      delay(2000);
      return;
    }
  }
  mqtt.loop();

  // Publicación periódica (telemetría + bandera alertaclima para la Placa 3)
  unsigned long ahora = millis();
  if (ahora - ultimaPublicacion >= INTERVALO_PUBLICACION_MS) {
    ultimaPublicacion = ahora;

    float temp = NAN, hum = NAN, presPa = NAN;
    // Lectura robusta ante fallos I2C puntuales
    for (int intento = 0; intento < 3; intento++) {
      temp = bme.readTemperature();
      hum = bme.readHumidity();
      presPa = bme.readPressure();
      if (!isnan(temp) && !isnan(hum) && !isnan(presPa))
        break;
      if (!reiniciarI2C())
        delay(200);
    }

    if (isnan(temp) || isnan(hum) || isnan(presPa)) {
      Serial.println(F("[WARN] Lectura BME280 inválida en este ciclo."));
      return;
    }

    float presHPa = presPa / 100.0f;
    bool alertaTemp = (temp > UMBRAL_TEMPERATURA);
    bool alertaHum = (hum > UMBRAL_HUMEDAD);

    jsonDoc.clear();
    jsonDoc["temperatura"] = round(temp * 10.0f) / 10.0f;
    jsonDoc["humedad"] = round(hum * 10.0f) / 10.0f;
    jsonDoc["presion"] = round(presHPa * 10.0f) / 10.0f;
    // La Placa 3 MQTT callback interpreta esta clave como alarma climática remota.
    jsonDoc["alertaclima"] = (alertaTemp || alertaHum);

    size_t n = serializeJson(jsonDoc, jsonBuffer, sizeof(jsonBuffer));
    if (n > 0 && mqtt.publish(TOPIC_PUBLISH_ATTRS, jsonBuffer)) {
      Serial.printf("[MQTT] CLIMA enviado T=%.1f H=%.1f P=%.1f alertaclima=%s\n",
                    temp, hum, presHPa, (alertaTemp || alertaHum) ? "SI" : "no");
    } else {
      Serial.println(F("[MQTT] Fallo publicando clima (buffer o broker)."));
    }
  }
}

// ═══════════════════════════════════════════════════════════════════════════
void conectarWiFi() {
  Serial.printf("[WiFi] Conectando a %s …\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int intentos = 0;
  while (WiFi.status() != WL_CONNECTED && intentos < 40) {
    delay(350);
    Serial.print('.');
    intentos++;
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print(F("[WiFi] OK IP="));
    Serial.println(WiFi.localIP());
  } else {
    Serial.println(F("[WiFi] ERROR — revisa SSID/contraseña en config.h"));
  }
}

// ═══════════════════════════════════════════════════════════════════════════
bool conectarMQTT() {
  Serial.print(F("[MQTT] Conectando… "));
  /*
   * Limpieza de sesión: connect(id, user, pass) pueden usarse si añades auth
   * al Mosquitto. Aquí broker anónimo como en clase.
   */
  if (mqtt.connect(MQTT_CLIENT_ID)) {
    Serial.println(F("OK"));
    return true;
  }
  Serial.print(F("fallo código "));
  Serial.println(mqtt.state());
  return false;
}

// ═══════════════════════════════════════════════════════════════════════════
/**
 * Recupera el bus I2C si una transacción quedó «colgada».
 * En esta placa solo re-inicializa el BME280 (no hay otros slaves críticos).
 */
bool reiniciarI2C() {
  Serial.println(F("[I2C] Recuperación del bus…"));
  Wire.end();
  delay(10);

  pinMode(PIN_I2C_SDA, OUTPUT);
  pinMode(PIN_I2C_SCL, OUTPUT);
  digitalWrite(PIN_I2C_SDA, HIGH);
  for (int i = 0; i < 9; i++) {
    digitalWrite(PIN_I2C_SCL, HIGH);
    delayMicroseconds(10);
    digitalWrite(PIN_I2C_SCL, LOW);
    delayMicroseconds(10);
  }
  digitalWrite(PIN_I2C_SDA, LOW);
  delayMicroseconds(5);
  digitalWrite(PIN_I2C_SCL, HIGH);
  delayMicroseconds(5);
  digitalWrite(PIN_I2C_SDA, HIGH);
  delayMicroseconds(10);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setTimeOut(I2C_TIMEOUT_MS);
  delay(80);

  if (!bme.begin(BME280_I2C_ADDR)) {
    Serial.println(F("[I2C] BME280 no OK tras recuperación"));
    return false;
  }
  Serial.println(F("[I2C] Bus recuperado."));
  return true;
}
