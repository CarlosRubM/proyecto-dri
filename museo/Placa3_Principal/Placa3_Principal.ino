/*
 * ═══════════════════════════════════════════════════════════════════════════
 * Placa3_Principal.ino — Museo distribuido: PLACA PRINCIPAL
 * ═══════════════════════════════════════════════════════════════════════════
 * • NFC PN532 + máquina de estados DESARMADO / ESPERANDO_PIN / ARMADO / ALARMA
 * • Servidor HTTP (puerto 80) para 2ª factor: PIN tras tarjeta autorizada
 * • LEDs (verde/rojo) + zumbador pasivo GPIO32 con TODAS las frecuencias aquí
 * • MQTT FIWARE: publica estado en /json/museo-key/esp32-main/attrs
 * • MQTT SUSCRIPCIÓN: escucha clima + vibración; si sistema ARMADO y llega alerta,
 *   pasa a ALARMA (LED rojo + patrón de zumbador), publicando el motivo.
 *
 * Librerías sugeridas (Gestión de Librerías / zip Adafruit):
 *   PN532 Adafruit NFC (PN532_I2C), Adafruit_PN532 deprecada → usar formato actual
 *   PubSubClient, ArduinoJson, WebServer/WiFi
 * ═══════════════════════════════════════════════════════════════════════════
 */

#include <SPI.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>

#define MQTT_MAX_PACKET_SIZE 512
#include <PubSubClient.h>
#include <PN532_I2C.h>
#include <PN532.h>
#include <ArduinoJson.h>
#include <esp_task_wdt.h>
#include "config.h"

// ── FRECUENCIAS DEL ZUMBADOR — SOLO ESTA PLACA (requisito enunciado) ───────────
#define FREQ_ARMADO        1047
#define FREQ_DESARMADO     523   // mismo tono “base” pitidos armar/desarmar
#define FREQ_ALARMA_VIB    880
#define FREQ_ALARMA_NFC    1318   // uso en alarma NFC / énfasis
#define FREQ_CLIMA_TEMP    660
#define FREQ_CLIMA_HUM     587    // diferencia tonal si quieres en pitidos info
#define FREQ_PIN_OK        1047
#define FREQ_PIN_MAL       200
#define FREQ_TIMEOUT       330
#define FREQ_ESPERANDO_PIN 700    // bip corto modo 2FA (parpadeo alterno LEDs)

PN532_I2C   pn532i2c(Wire);
PN532       nfc(pn532i2c);

WiFiClient   wifiClient;
PubSubClient mqtt(wifiClient);
WebServer    webServer(80);

enum Estado : uint8_t { DESARMADO, ESPERANDO_PIN, ARMADO, ALARMA };
Estado estadoActual   = DESARMADO;
Estado estadoObjetivo = ARMADO;

unsigned long ultimoParpadeo       = 0;
unsigned long tiempoEsperandoPin   = 0;
bool          ledToggle            = false;
bool          toneToggle           = false;

/**
 * Tono del zumbador en estado ALARMA según el origen del evento:
 *   vibración remota (terremoto/golpe), intruso NFC no autorizado, o clima remoto.
 * Se asigna JUSTO ANTES de cambiarEstado(ALARMA) en cada camino.
 */
enum AlarmaPerfilSonido : uint8_t {
  ALARMA_PERFIL_VIBRACION = 0,
  ALARMA_PERFIL_NFC       = 1,
  ALARMA_PERFIL_CLIMA     = 2
};
AlarmaPerfilSonido alarmaPerfilSonidoActual = ALARMA_PERFIL_VIBRACION;

/** Frecuencia (Hz) para el parpadeo continuo de gestionarAlarma() */
static uint16_t frecuenciaAlarmaDesdePerfil() {
  switch (alarmaPerfilSonidoActual) {
    case ALARMA_PERFIL_NFC:
      return FREQ_ALARMA_NFC;
    case ALARMA_PERFIL_CLIMA:
      return FREQ_CLIMA_TEMP;
    case ALARMA_PERFIL_VIBRACION:
    default:
      return FREQ_ALARMA_VIB;
  }
}

StaticJsonDocument<256> jsonDoc;
char                    jsonBuffer[256];

void cambiarEstado(Estado s);
void publicarEstadoMQTT(const String& estado, const String& tipo);
void setLed(bool rojo, bool verde);
void pitidoCorto(int frecuenciaHz, int duracionMs);
void pitidoArmar();
void pitidoDesarmar();
void conectarWiFi();
bool conectarMQTT();
void mqttCallback(char* topic, byte* payload, unsigned int length);
bool compararUID(uint8_t* a, uint8_t aLen, uint8_t* b, uint8_t bLen);

void gestionarAlarma();
void gestionarEsperandoPin();
void leerNFC();

bool reiniciarI2C_PN532(); // Esta placa: solo PN532 en I2C (sin BME/ADXL).

// ═══════════════════════════════════════════════════════════════════════════
// --- Página web del PIN — misma UX que monolítico ---
// ═══════════════════════════════════════════════════════════════════════════
const char* htmlPin = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Museo Protegido - PIN</title>
<style>
body{margin:0;font-family:Arial,sans-serif;background:#0f0f1a;color:#fff;
display:flex;flex-direction:column;align-items:center;justify-content:center;min-height:100vh}
h1{color:#e94560;font-size:1.5em;margin-bottom:5px}
p{color:#aaa;font-size:.9em;margin-bottom:20px}
#display{font-size:2.5em;letter-spacing:12px;background:#16213e;
border:2px solid #0f3460;padding:15px 30px;border-radius:12px;min-width:220px;text-align:center;margin-bottom:20px}
.grid{display:grid;grid-template-columns:repeat(3,80px);gap:10px}
.btn{background:#16213e;border:2px solid #0f3460;color:#fff;font-size:1.6em;
padding:18px;border-radius:10px;cursor:pointer;transition:.1s}
.btn:active{background:#e94560;border-color:#e94560}
.wide{grid-column:span 3}
#submit{background:#e94560;border:none;color:#fff;font-size:1.1em;
padding:14px;border-radius:10px;cursor:pointer;width:100%;margin-top:10px}
#msg{margin-top:20px;font-size:1.1em;min-height:30px;font-weight:bold}
</style></head><body>
<h1>MUSEO PROTEGIDO</h1>
<p>Introduce el PIN tras acercar la tarjeta NFC</p>
<div id="display">----</div>
<div class="grid">
  <button class="btn" onclick="d(1)">1</button><button class="btn" onclick="d(2)">2</button><button class="btn" onclick="d(3)">3</button>
  <button class="btn" onclick="d(4)">4</button><button class="btn" onclick="d(5)">5</button><button class="btn" onclick="d(6)">6</button>
  <button class="btn" onclick="d(7)">7</button><button class="btn" onclick="d(8)">8</button><button class="btn" onclick="d(9)">9</button>
  <button class="btn" onclick="borrar()">DEL</button><button class="btn" onclick="d(0)">0</button><button class="btn" onclick="limpiar()">C</button>
  <button id="submit" class="wide" onclick="enviar()">CONFIRMAR PIN</button>
</div>
<div id="msg"></div>
<script>
let pin='';
function d(n){if(pin.length<6)pin+=n;act()}
function borrar(){pin=pin.slice(0,-1);act()}
function limpiar(){pin='';act()}
function act(){let s='';for(let i=0;i<pin.length;i++)s+='\u25CF';document.getElementById('display').textContent=s||'----'}
function enviar(){
  if(!pin){document.getElementById('msg').textContent='Introduce el PIN primero.';return}
  fetch('/pin',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'pin='+encodeURIComponent(pin)})
  .then(r=>r.text()).then(t=>{
    const ok=t.includes('correcto');
    document.getElementById('msg').style.color=ok?'#4caf50':'#e94560';
    document.getElementById('msg').textContent=t;
    pin='';act();
  });
}
</script></body></html>
)rawliteral";

// ═══════════════════════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println(F("=== MUSEO — Placa 3 PRINCIPAL (NFC/LED/Buzzer/MQTT) ==="));

  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_ZUMBADOR, OUTPUT);
  noTone(PIN_ZUMBADOR);
  setLed(false, true);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setTimeOut(I2C_TIMEOUT_MS);
  delay(180);

  nfc.begin();
  uint32_t ver = 0;
  for (int i = 0; i < 6 && ver == 0; i++) {
    ver = nfc.getFirmwareVersion();
    if (!ver) delay(400);
  }
  if (!ver) {
    Serial.println(F("[ERROR] PN532 no encontrado — revisar I2C."));
    while (true) delay(1000);
  }
  nfc.SAMConfig();
  Serial.println(F("[OK] PN532 listo"));

  conectarWiFi();
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  while (!conectarMQTT()) {
    Serial.println(F("[MQTT] Reintento conexión/suscripción…"));
    delay(3000);
  }

  webServer.on("/", HTTP_GET, []() {
    webServer.send(200, "text/html", htmlPin);
  });

  webServer.on("/pin", HTTP_POST, []() {
    if (!webServer.hasArg("pin")) {
      webServer.send(400, "text/plain", "Error: falta el campo PIN");
      return;
    }
    String pinRecibido = webServer.arg("pin");
    if (pinRecibido == PIN_SEGURIDAD) {
      Serial.println(F("[2FA] PIN correcto"));
      pitidoCorto(FREQ_PIN_OK, 150);
      cambiarEstado(estadoObjetivo);
      webServer.send(200, "text/plain", "PIN correcto. Sistema actualizado.");
    } else {
      Serial.println(String("[2FA] PIN incorrecto → ") + pinRecibido);
      pitidoCorto(FREQ_PIN_MAL, 400);
      publicarEstadoMQTT("pin-incorrecto", "autenticacion-fallida");
      cambiarEstado(DESARMADO);
      webServer.send(200, "text/plain", "PIN incorrecto. Sistema bloqueado.");
    }
  });

  webServer.begin();
  Serial.print(F("[HTTP] Servidor PIN → http://"));
  Serial.println(WiFi.localIP());

  esp_task_wdt_config_t wdt_cfg = {
    .timeout_ms     = static_cast<uint32_t>(WDT_TIMEOUT_MS),
    .idle_core_mask = 0,
    .trigger_panic  = true
  };
  esp_task_wdt_reconfigure(&wdt_cfg);
  esp_task_wdt_add(NULL);

  Serial.println(F(">>> Listo. Estado inicial DESARMADO."));
}

// ═══════════════════════════════════════════════════════════════════════════
void loop() {
  esp_task_wdt_reset();

  if (WiFi.status() != WL_CONNECTED)
    conectarWiFi();

  if (!mqtt.connected()) {
    if (!conectarMQTT())
      Serial.println(F("[MQTT] sin conexion — próximo ciclo."));
  }
  mqtt.loop();

  webServer.handleClient();

  switch (estadoActual) {
    case ESPERANDO_PIN:
      gestionarEsperandoPin();
      break;
    case ARMADO:
      break;
    case ALARMA:
      gestionarAlarma();
      break;
    default:
      break;
  }

  // NFC se evalúa siempre para fluida respuesta física al tag
  leerNFC();
}

// ═══════════════════════════════════════════════════════════════════════════
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  if (estadoActual != ARMADO)
    return; // solo reaccionar remotamente cuando el cuadro está ARMADO

  char msg[256];
  unsigned int copia = (length > sizeof(msg) - 1) ? sizeof(msg) - 1 : length;
  memcpy(msg, payload, copia);
  msg[copia] = '\0';

  StaticJsonDocument<256> doc;
  DeserializationError err = deserializeJson(doc, msg);
  if (err) {
    Serial.printf("[MQTT CB] JSON err: %s\n", err.c_str());
    return;
  }

  bool remotoCritico = false;
  const char* motivoTipo = "";

  if (strcmp(topic, TOPIC_SUBSCRIBE_CLIMA) == 0) {
    bool ac = doc["alertaclima"] | false;
    if (ac) {
      remotoCritico = true;
      alarmaPerfilSonidoActual = ALARMA_PERFIL_CLIMA;
      motivoTipo = "clima-remoto";
      float t = doc["temperatura"] | NAN;
      float h = doc["humedad"] | NAN;
      Serial.printf("[MQTT] Alerta CLIMA remota T=%.1f H=%.1f\n", t, h);
      if (!isnan(t) && t > 30.0f) pitidoCorto(FREQ_CLIMA_TEMP, 120);
      else pitidoCorto(FREQ_CLIMA_HUM, 120); // marca sonora rápida informativa
    }
  } else if (strcmp(topic, TOPIC_SUBSCRIBE_VIBRACION) == 0) {
    bool av = doc["alarmavibracion"] | false;
    float dlt = doc["delta"] | 0.0f;
    if (av) {
      remotoCritico = true;
      alarmaPerfilSonidoActual = ALARMA_PERFIL_VIBRACION;
      motivoTipo = "vibracion-remota";
      Serial.printf("[MQTT] Alerta VIBRACION remota delta=%.2f\n", dlt);
      pitidoCorto(FREQ_ALARMA_VIB, 100);
    }
  }

  if (remotoCritico) {
    cambiarEstado(ALARMA);
    publicarEstadoMQTT("alarma", motivoTipo);
  }
}

// ═══════════════════════════════════════════════════════════════════════════
void leerNFC() {
  Wire.beginTransmission(0x24);
  byte i2cerr = Wire.endTransmission();
  if (i2cerr != 0) {
    Serial.println(F("[NFC/I2C] Esclavo 0x24 no responde — recuperación…"));
    if (!reiniciarI2C_PN532()) {
      Serial.println(F("[HALT] PN532 KO — reinicio ESP."));
      delay(1500);
      ESP.restart();
    }
    return;
  }

  uint8_t uid[10];
  uint8_t uidLen = 0;
  if (!nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen, 52))
    return;

  Serial.print(F("UID: "));
  for (uint8_t i = 0; i < uidLen; i++) {
    Serial.printf("%02X ", uid[i]);
  }
  Serial.println();

  bool ok =
      compararUID(uid, uidLen, UID_GUARDIA, UID_GUARDIA_LEN)
      || compararUID(uid, uidLen, UID_LLAVERO, UID_LLAVERO_LEN);

  if (ok) {
    Serial.println(F("[NFC] AUTORIZADO — flujo 2FA"));
    if (estadoActual == DESARMADO) {
      estadoObjetivo = ARMADO;
      cambiarEstado(ESPERANDO_PIN);
    } else if (estadoActual == ARMADO || estadoActual == ALARMA) {
      estadoObjetivo = DESARMADO;
      cambiarEstado(ESPERANDO_PIN);
    } else if (estadoActual == ESPERANDO_PIN) {
      tiempoEsperandoPin = millis();
      Serial.println(F("[2FA] reinicio cuenta atrás PIN"));
    }
    return;
  }

  Serial.println(F("[NFC] NO AUTORIZADO — ALARMA local"));
  if (estadoActual != ALARMA) {
    alarmaPerfilSonidoActual = ALARMA_PERFIL_NFC;
    cambiarEstado(ALARMA);
    publicarEstadoMQTT("alarma", "nfc-no-autorizado");
  }
}

// ═══════════════════════════════════════════════════════════════════════════
void cambiarEstado(Estado s) {
  estadoActual = s;
  noTone(PIN_ZUMBADOR);

  switch (s) {
    case DESARMADO:
      Serial.println(F("[ESTADO] DESARMADO"));
      setLed(false, true);
      pitidoDesarmar();
      publicarEstadoMQTT("desarmado", "");
      break;

    case ESPERANDO_PIN:
      Serial.println(F("[ESTADO] ESPERANDO_PIN — abrir web del ESP"));
      tiempoEsperandoPin = millis();
      ultimoParpadeo = 0;
      ledToggle = false;
      publicarEstadoMQTT("esperando-pin", "");
      break;

    case ARMADO:
      Serial.println(F("[ESTADO] ARMADO"));
      setLed(true, false);
      pitidoArmar();
      publicarEstadoMQTT("armado", "");
      break;

    case ALARMA:
      Serial.println(F("[ESTADO] ALARMA"));
      ultimoParpadeo = 0;
      toneToggle = false;
      setLed(true, false); /* rojo ON hasta que gestionarAlarma oscile */
      break;

    default:
      break;
  }
}

void gestionarEsperandoPin() {
  if (millis() - tiempoEsperandoPin > TIMEOUT_PIN_MS) {
    Serial.println(F("[2FA] TIMEOUT PIN"));
    noTone(PIN_ZUMBADOR);
    pitidoCorto(FREQ_TIMEOUT, 200);
    publicarEstadoMQTT("timeout-pin", "");
    cambiarEstado(DESARMADO);
    return;
  }
  if (millis() - ultimoParpadeo > 300) {
    ultimoParpadeo = millis();
    ledToggle = !ledToggle;
    setLed(ledToggle, !ledToggle);
    if (ledToggle)
      tone(PIN_ZUMBADOR, FREQ_ESPERANDO_PIN, 80);
  }
}

void gestionarAlarma() {
  if (millis() - ultimoParpadeo > 350) {
    ultimoParpadeo = millis();
    toneToggle = !toneToggle;
    setLed(toneToggle, false); // sólo ROJO «parpadea»
    if (toneToggle)
      tone(PIN_ZUMBADOR, frecuenciaAlarmaDesdePerfil());
    else
      noTone(PIN_ZUMBADOR);
  }
}

void publicarEstadoMQTT(const String& estado, const String& tipo) {
  if (!mqtt.connected())
    return;
  jsonDoc.clear();
  jsonDoc["estado"] = estado;
  jsonDoc["tipo"]   = tipo.length() ? tipo.c_str() : "";
  serializeJson(jsonDoc, jsonBuffer, sizeof(jsonBuffer));
  mqtt.publish(TOPIC_PUBLISH_MAIN_ATTRS, jsonBuffer);
}

void setLed(bool rojo, bool verde) {
  digitalWrite(PIN_LED_ROJO, rojo ? HIGH : LOW);
  digitalWrite(PIN_LED_VERDE, verde ? HIGH : LOW);
}

void pitidoCorto(int frecuenciaHz, int duracionMs) {
  tone(PIN_ZUMBADOR, frecuenciaHz, duracionMs);
}

void pitidoArmar() {
  tone(PIN_ZUMBADOR, FREQ_DESARMADO, 100);
  delay(150);
  tone(PIN_ZUMBADOR, FREQ_ARMADO, 150);
}

void pitidoDesarmar() {
  tone(PIN_ZUMBADOR, FREQ_ARMADO, 100);
  delay(150);
  tone(PIN_ZUMBADOR, FREQ_DESARMADO, 150);
}

bool compararUID(uint8_t* a, uint8_t aLen, uint8_t* b, uint8_t bLen) {
  if (aLen != bLen) return false;
  for (uint8_t i = 0; i < aLen; i++)
    if (a[i] != b[i]) return false;
  return true;
}

void conectarWiFi() {
  Serial.printf("[WiFi] %s\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned t = 0;
  while (WiFi.status() != WL_CONNECTED && t++ < 45) {
    delay(300);
    Serial.print('.');
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println(WiFi.localIP());
  }
}

bool conectarMQTT() {
  Serial.print(F("[MQTT] connect… "));
  if (mqtt.connect(MQTT_CLIENT_ID)) {
    // Re-suscripción tras cada nueva sesión MQTT
    if (mqtt.subscribe(TOPIC_SUBSCRIBE_CLIMA)) {
      Serial.print(F("[SUB] "));
      Serial.println(TOPIC_SUBSCRIBE_CLIMA);
    } else return false;

    if (mqtt.subscribe(TOPIC_SUBSCRIBE_VIBRACION)) {
      Serial.print(F("[SUB] "));
      Serial.println(TOPIC_SUBSCRIBE_VIBRACION);
    } else return false;

    Serial.println(F("[MQTT] OK (+ topics remotos Placa1/Placa2)"));
    return true;
  }

  Serial.print(F(" MQTT state="));
  Serial.println(mqtt.state());
  return false;
}

bool reiniciarI2C_PN532() {
  Wire.end();
  delay(12);
  // 9 pulsos SCL liberación típica
  pinMode(PIN_I2C_SDA, OUTPUT);
  pinMode(PIN_I2C_SCL, OUTPUT);
  digitalWrite(PIN_I2C_SDA, HIGH);
  for (int i = 0; i < 9; i++) {
    digitalWrite(PIN_I2C_SCL, HIGH);
    delayMicroseconds(12);
    digitalWrite(PIN_I2C_SCL, LOW);
    delayMicroseconds(12);
  }
  digitalWrite(PIN_I2C_SDA, LOW);
  delayMicroseconds(6);
  digitalWrite(PIN_I2C_SCL, HIGH);
  delayMicroseconds(6);
  digitalWrite(PIN_I2C_SDA, HIGH);
  delayMicroseconds(15);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setTimeOut(I2C_TIMEOUT_MS);
  delay(120);

  nfc.begin();
  uint32_t ver = nfc.getFirmwareVersion();
  if (!ver)
    return false;
  nfc.SAMConfig();
  Serial.println(F("[I2C] PN532 recuperado."));
  return true;
}
