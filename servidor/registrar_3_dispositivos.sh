#!/usr/bin/env bash
# ═══════════════════════════════════════════════════════════════════════════
# Registro FIWARE — 3 dispositivos MQTT bajo museo-key (tipo ObraDeArte)
# Ejecutar en Linux/Mac/WSL con Docker Compose ya arriba.
# ═══════════════════════════════════════════════════════════════════════════

set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$DIR"

echo ""
echo "═══════════════════════════════════════════════════════════════════════════"
echo "[1/2] Servicio museo-key + entity_type ObraDeArte"
echo "═══════════════════════════════════════════════════════════════════════════"

curl -s -S -X POST "http://localhost:4041/iot/services" \
  -H "Content-Type: application/json" \
  -H "fiware-service: museo" \
  -H "fiware-servicepath: /" \
  --data-binary "@service_museo.json"

echo ""
echo ""
echo "═══════════════════════════════════════════════════════════════════════════"
echo "[2/2] Alta de los tres dispositivos (clima / vibracion / principal)"
echo "═══════════════════════════════════════════════════════════════════════════"

curl -s -S -X POST "http://localhost:4041/iot/devices" \
  -H "Content-Type: application/json" \
  -H "fiware-service: museo" \
  -H "fiware-servicepath: /" \
  --data-binary "@devices_3_obras.json"

echo ""
echo ""
echo "Listo. Consulta ejemplo en Orion:"
echo '  curl -s "http://localhost:1026/v2/entities?options=keyValues"' \
       '-H "fiware-service: museo" -H "fiware-servicepath: /"'
