// ═══════════════════════════════════════════════════════════════════════════
// config_comun.h — RED Y BROKER COMPARTIDOS (las 3 placas del museo)
// ═══════════════════════════════════════════════════════════════════════════
// Edita SOLO este archivo para Wi-Fi / IP del PC con Docker / apikey MQTT.
// Así evitas olvidar actualizar una placa el día de la demo.
//
// Incluir desde cada carpeta de placa con:  #include "../config_comun.h"
// ═══════════════════════════════════════════════════════════════════════════

#ifndef CONFIG_COMUN_MUSEO_H
#define CONFIG_COMUN_MUSEO_H

#define WIFI_SSID       "WIFI"
#define WIFI_PASSWORD   "pepelu12"

/** IP del ordenador donde corre Mosquitto (Docker). No uses "localhost" en el ESP. */
#define MQTT_SERVER     "10.23.113.124"
#define MQTT_PORT       1883

/** Debe coincidir con servidor/service_museo.json y registrar_3_dispositivos.* */
#define MUSEO_MQTT_APIKEY "museo-key"

#endif
