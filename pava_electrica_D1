#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <SinricPro.h>
#include <SinricProSwitch.h>

// 1. Tus datos de Wi-Fi 2.4 GHz
#define WIFI_SSID         "TU_WIFI"
#define WIFI_PASS         "TU_CLAVE_WIFI"

// 2. Tus credenciales de Sinric Pro (el Switch de la pava)
#define APP_KEY           "TU_APP_KEY"
#define APP_SECRET        "TU_APP_SECRET"
#define SWITCH_ID_PAVA    "TU_DEVICE_ID_PAVA"

// Pin D5 (GPIO 14) en Wemos D1 Mini -> Resistencia 220/330 ohm -> Pin 1 (Ánodo) del PC817
#define OPTO_PIN          14  

// Duración de la pulsación simulada en milisegundos (300 ms = toque de dedo)
const unsigned long PULSE_DURATION_MS = 300;

bool pressing = false;
unsigned long pressStartTime = 0;

bool onPowerStatePava(const String &deviceId, bool &state) {
  if (state) {
    Serial.println("Simulando pulsacion en la pava...");
    digitalWrite(OPTO_PIN, HIGH); // Enciende el LED del optoacoplador (cierra el botón)
    pressing = true;
    pressStartTime = millis();
  }
  return true;
}

void setup() {
  Serial.begin(115200);
  
  pinMode(OPTO_PIN, OUTPUT);
  digitalWrite(OPTO_PIN, LOW); // Optoacoplador apagado al arrancar

  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Conectando a Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println("\nWi-Fi conectado!");

  SinricProSwitch& pavaSwitch = SinricPro[SWITCH_ID_PAVA];
  pavaSwitch.onPowerState(onPowerStatePava);

  SinricPro.onConnected([]() { Serial.println("Conectado a Sinric Pro"); });
  SinricPro.onDisconnected([]() { Serial.println("Desconectado de Sinric Pro"); });
  SinricPro.begin(APP_KEY, APP_SECRET);
}

void loop() {
  SinricPro.handle();

  // Suelta el botón automáticamente tras 300 ms
  if (pressing && (millis() - pressStartTime >= PULSE_DURATION_MS)) {
    digitalWrite(OPTO_PIN, LOW); // Suelta el botón
    pressing = false;
    Serial.println("Boton soltado.");

    // Devuelve el interruptor a OFF en Google Home para que siempre esté listo para otro toque
    SinricProSwitch& pavaSwitch = SinricPro[SWITCH_ID_PAVA];
    pavaSwitch.sendPowerStateEvent(false);
  }
}
