@echo off
chcp 65001 >nul
setlocal

REM PPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPP
REM  Registro FIWARE  3 dispositivos MQTT bajo museo-key (tipo ObraDeArte)
REM  Ejecutar con Docker ya levantado (iot-agent puerto 4041 en localhost).
REM  Los JSON estýn en esta misma carpeta:
REM      service_museo.json       ý servicio con apiKey museo-key
REM      devices_3_obras.json    ý esp32-clima, esp32-vib, esp32-main
REM PPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPP

cd /d "%~dp0"

echo.
echo PPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPP
echo [1/2] Servicio museo-key + entity_type ObraDeArte
echo PPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPP

curl.exe -s -S -X POST "http://localhost:4041/iot/services" ^
  -H "Content-Type: application/json" ^
  -H "fiware-service: museo" ^
  -H "fiware-servicepath: /" ^
  --data-binary "@service_museo.json"
echo.

echo.
echo PPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPP
echo [2/2] Alta de los tres dispositivos (clima / vibracion / principal)
echo PPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPP

curl.exe -s -S -X POST "http://localhost:4041/iot/devices" ^
  -H "Content-Type: application/json" ^
  -H "fiware-service: museo" ^
  -H "fiware-servicepath: /" ^
  --data-binary "@devices_3_obras.json"
echo.

echo.
echo Listo. Comprobacion sugerida (entidades Orion):
echo   curl -s "http://localhost:1026/v2/entities?options=keyValues" -H "fiware-service: museo" -H "fiware-servicepath: /"
echo.
pause
