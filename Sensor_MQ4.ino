#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <SinricPro.h>
#include <SinricProContactsensor.h>

// 1. Tus datos de Wi-Fi 2.4 GHz
#define WIFI_SSID         "TU_WIFI"
#define WIFI_PASS         "TU_CLAVE_WIFI"

// 2. Tus credenciales de Sinric Pro (creá un dispositivo tipo "Contact Sensor")
#define APP_KEY           "TU_APP_KEY"
#define APP_SECRET        "TU_APP_SECRET"
#define GAS_SENSOR_ID     "TU_CONTACT_SENSOR_ID"

// Pines
const int MQ_ANALOG_PIN  = A0; // Con resistencia de 10k en serie desde AO
const int MQ_DIGITAL_PIN = D5; // GPIO 14 (opcional, conectado a DO)

// Calibración y tiempos
const unsigned long WARMUP_TIME_MS = 180000; // 3 minutos de gracia al encender (180.000 ms)
const int UMBRAL_ALARMA  = 550;              // Valor que dispara la alerta
const int UMBRAL_NORMAL  = 450;              // Valor al que debe bajar para resetear la alerta

unsigned long bootTime = 0;
bool alarmaActiva = false;
unsigned long ultimaLectura = 0;

ESP8266WebServer server(80);

// Web local en tiempo real
void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Detector de Gas Sinric</title>
  <style>
    body { font-family: Arial, sans-serif; background: #121212; color: #f0f0f0; text-align: center; padding: 20px; }
    .card { background: #1e1e1e; max-width: 400px; margin: 20px auto; padding: 25px; border-radius: 15px; box-shadow: 0 4px 15px rgba(0,0,0,0.5); }
    .valor { font-size: 3.5rem; font-weight: bold; margin: 10px 0; color: #00e676; }
    .estado { font-size: 1.2rem; font-weight: bold; padding: 12px; border-radius: 8px; margin-top: 15px; }
    .ok { background: #1b5e20; color: #a5d6a7; }
    .warmup { background: #e65100; color: #ffe0b2; }
    .alerta { background: #b71c1c; color: #ffcdd2; animation: parpadeo 0.6s infinite; }
    @keyframes parpadeo { 50% { opacity: 0.6; } }
    .sub { color: #999; font-size: 0.9rem; }
  </style>
</head>
<body>
  <div class="card">
    <h2>Detector de Gas (MQ-4)</h2>
    <div id="raw" class="valor">--</div>
    <div id="info" class="sub">Conectando...</div>
    <div id="estado" class="estado warmup">Iniciando...</div>
  </div>
  <script>
    setInterval(() => {
      fetch('/datos').then(r => r.json()).then(d => {
        document.getElementById('raw').innerText = d.raw;
        document.getElementById('info').innerText = 'Umbral Alarma: ' + d.umbral + ' | Sinric: ' + (d.sinric ? 'OK' : 'Offline');
        const est = document.getElementById('estado');
        if (d.warmup > 0) {
          est.className = 'estado warmup';
          est.innerText = '⏳ PRECALENTANDO (' + d.warmup + 's)';
          document.getElementById('raw').style.color = '#ffa726';
        } else if (d.alerta) {
          est.className = 'estado alerta';
          est.innerText = '⚠️ ALERTA DE GAS ENVIADA';
          document.getElementById('raw').style.color = '#ff1744';
        } else {
          est.className = 'estado ok';
          est.innerText = '✅ VIGILANDO - AIRE LIMPIO';
          document.getElementById('raw').style.color = '#00e676';
        }
      });
    }, 500);
  </script>
</body>
</html>
)rawliteral";
  server.send(200, "text/html", html);
}

void handleDatos() {
  int raw = analogRead(MQ_ANALOG_PIN);
  unsigned long elapsed = millis() - bootTime;
  long segRestantes = (elapsed < WARMUP_TIME_MS) ? ((WARMUP_TIME_MS - elapsed) / 1000) : 0;

  String json = "{";
  json += "\"raw\":" + String(raw) + ",";
  json += "\"umbral\":" + String(UMBRAL_ALARMA) + ",";
  json += "\"warmup\":" + String(segRestantes) + ",";
  json += "\"alerta\":" + String(alarmaActiva ? "true" : "false") + ",";
  json += "\"sinric\":" + String(SinricPro.isConnected() ? "true" : "false");
  json += "}";

  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  pinMode(MQ_DIGITAL_PIN, INPUT);
  bootTime = millis();

  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Conectando a Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.printf("\nConectado! IP: %s\n", WiFi.localIP().toString().c_str());

  // Inicializar Sinric Pro como Contact Sensor (false = cerrado/normal, true = abierto/alarma)
  SinricProContactsensor& gasSensor = SinricPro[GAS_SENSOR_ID];
  SinricPro.onConnected([]() { Serial.println("Conectado a Sinric Pro"); });
  SinricPro.onDisconnected([]() { Serial.println("Desconectado de Sinric Pro"); });
  SinricPro.begin(APP_KEY, APP_SECRET);

  server.on("/", handleRoot);
  server.on("/datos", handleDatos);
  server.begin();
}

void loop() {
  server.handleClient();
  SinricPro.handle();

  // Evalúa el sensor cada 500 ms
  if (millis() - ultimaLectura >= 500) {
    ultimaLectura = millis();

    // Si todavía está dentro de los 3 minutos de gracia, no dispara alarmas
    if (millis() - bootTime < WARMUP_TIME_MS) {
      return;
    }

    int raw = analogRead(MQ_ANALOG_PIN);
    bool digitalDetectado = (digitalRead(MQ_DIGITAL_PIN) == LOW);

    // Dispara alerta si supera UMBRAL_ALARMA (o si DO baja a LOW)
    if (!alarmaActiva && (raw >= UMBRAL_ALARMA || digitalDetectado)) {
      alarmaActiva = true;
      Serial.println("¡ALERTA DE GAS! Enviando notificacion a Sinric Pro...");
      SinricProContactsensor& gasSensor = SinricPro[GAS_SENSOR_ID];
      gasSensor.sendContactEvent(true); // true = Sensor Abierto (Alerta)
    }
    // Restaura a normal cuando el gas se disipa por debajo de UMBRAL_NORMAL
    else if (alarmaActiva && raw <= UMBRAL_NORMAL && !digitalDetectado) {
      alarmaActiva = false;
      Serial.println("Gas disipado. Restaurando estado normal en Sinric Pro.");
      SinricProContactsensor& gasSensor = SinricPro[GAS_SENSOR_ID];
      gasSensor.sendContactEvent(false); // false = Sensor Cerrado (Normal)
    }
  }
}
