/*
 * ═══════════════════════════════════════════════════════════════════════════
 * Placa2_Vibracion.ino — Museo distribuido: SOLO DETECCIÓN DE VIBRACIÓN (ADXL343)
 * ═══════════════════════════════════════════════════════════════════════════
 *
 * Calcula Δ = ‖a(t) - a(t-1)‖ usando las componentes del evento Adafruit.
 * Publica continuamente delta y alarmavibracion para que Orion/FIWARE tenga historia
 * y la Placa 3 (MQTT subscribe) pueda reaccionar físicamente.
 *
 * Librerías:
 *   - Adafruit ADXL343 (+ Adafruit Unified Sensor)
 *   - PubSubClient, ArduinoJson, WiFi
 * ═══════════════════════════════════════════════════════════════════════════
 */

#include <Wire.h>
#include <WiFi.h>

#define MQTT_MAX_PACKET_SIZE 512
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Adafruit_ADXL343.h>
#include <esp_task_wdt.h>
#include <cmath>
#include "config.h"

Adafruit_ADXL343 adxl = Adafruit_ADXL343(54321); // número arbitrario único interno Adafruit

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

StaticJsonDocument<192> jsonDoc;
char jsonBuffer[192];

// Referencia Δ (igual filosofía que el monolito)
float accelPrevX = 0, accelPrevY = 0, accelPrevZ = 0;
bool referenciaLista = false;

unsigned long ultimoMuestreo = 0;

void conectarWiFi();
bool conectarMQTT();

// ═══════════════════════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println(F("=== MUSEO — Placa 2 VIBRACIÓN (ADXL343) ==="));

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setTimeOut(I2C_TIMEOUT_MS);
  delay(150);

  bool ok = false;
  for (int i = 0; i < 5 && !ok; i++) {
    ok = adxl.begin(ADXL343_I2C_ADDR);
    if (!ok) {
      Serial.println(F("[ADXL] Reintentando…"));
      delay(400);
    }
  }
  if (!ok) {
    Serial.println(F("[ERROR] ADXL343 no encontrado."));
    while (true) delay(1000);
  }
  adxl.setRange(ADXL343_RANGE_4_G);
  Serial.println(F("[OK] ADXL343 listo"));

  // Primera lectura para inicializar prev
  sensors_event_t evInit;
  adxl.getEvent(&evInit);
  accelPrevX = evInit.acceleration.x;
  accelPrevY = evInit.acceleration.y;
  accelPrevZ = evInit.acceleration.z;
  referenciaLista = true;

  conectarWiFi();
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  while (!conectarMQTT()) {
    Serial.println(F("[MQTT] Reintento…"));
    delay(3000);
  }

  esp_task_wdt_config_t wdt_cfg = {
    .timeout_ms     = static_cast<uint32_t>(WDT_TIMEOUT_MS),
    .idle_core_mask = 0,
    .trigger_panic  = true
  };
  esp_task_wdt_reconfigure(&wdt_cfg);
  esp_task_wdt_add(NULL);
}

// ═══════════════════════════════════════════════════════════════════════════
void loop() {
  esp_task_wdt_reset();

  if (WiFi.status() != WL_CONNECTED)
    conectarWiFi();

  if (!mqtt.connected()) {
    if (!conectarMQTT()) {
      delay(2000);
      return;
    }
  }
  mqtt.loop();

  unsigned long ahora = millis();
  if (ahora - ultimoMuestreo < INTERVALO_MUESTREO_MS)
    return;
  ultimoMuestreo = ahora;

  sensors_event_t ev;
  adxl.getEvent(&ev);

  float dx = ev.acceleration.x - accelPrevX;
  float dy = ev.acceleration.y - accelPrevY;
  float dz = ev.acceleration.z - accelPrevZ;
  float delta = sqrtf(dx * dx + dy * dy + dz * dz);

  accelPrevX = ev.acceleration.x;
  accelPrevY = ev.acceleration.y;
  accelPrevZ = ev.acceleration.z;

  bool alarma = referenciaLista && (delta > UMBRAL_VIBRACION);

  jsonDoc.clear();
  jsonDoc["delta"] = round(delta * 100.0f) / 100.0f;
  jsonDoc["alarmavibracion"] = alarma;

  size_t n = serializeJson(jsonDoc, jsonBuffer, sizeof(jsonBuffer));
  if (n > 0 && mqtt.publish(TOPIC_PUBLISH_ATTRS, jsonBuffer)) {
    if (alarma)
      Serial.printf("[MQTT] ¡ALARM! delta=%.2f (>%.2f)\n", delta, UMBRAL_VIBRACION);
    else if ((ahora % 5000UL) < INTERVALO_MUESTREO_MS) // traza liviana cada ~5 s
      Serial.printf("[MQTT] delta=%.2f OK\n", delta);
  } else if (n == 0) {
    Serial.println(F("[JSON] Serialize overflow"));
  } else {
    Serial.println(F("[MQTT] publish fallido"));
  }
}

// ═══════════════════════════════════════════════════════════════════════════
void conectarWiFi() {
  Serial.printf("[WiFi] %s\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int t = 0;
  while (WiFi.status() != WL_CONNECTED && t++ < 40) {
    delay(300);
    Serial.print('.');
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED)
    Serial.println(WiFi.localIP());
}

bool conectarMQTT() {
  Serial.print(F("[MQTT] "));
  if (mqtt.connect(MQTT_CLIENT_ID)) {
    Serial.println(F("OK"));
    return true;
  }
  Serial.println(mqtt.state());
  return false;
}

