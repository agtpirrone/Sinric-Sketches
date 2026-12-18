#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <SinricPro.h>
#include <SinricProSwitch.h>

#define WIFI_SSID         "TU_WIFI"
#define WIFI_PASS         "TU_CLAVE_WIFI"

#define APP_KEY           "TU_APP_KEY"
#define APP_SECRET        "TU_APP_SECRET"
#define SWITCH_ID_PAVA    "TU_DEVICE_ID_PAVA"

// Usamos los GPIO reales del chip (D7 = GPIO 13, D8 = GPIO 15)
const int PIN_A = 13; // D7
const int PIN_B = 15; // D8

const unsigned long PULSE_DURATION_MS = 300;
bool pressing = false;
unsigned long pressStartTime = 0;

void apagarOpto() {
  // Corta completamente la energía en ambos pines (0V en los dos)
  pinMode(PIN_A, OUTPUT);
  digitalWrite(PIN_A, LOW);
  pinMode(PIN_B, OUTPUT);
  digitalWrite(PIN_B, LOW);
}

void encenderOpto() {
  // Pone PIN_A en 3.3V y PIN_B en 0V (si está soldado al revés, solo invertí HIGH y LOW acá)
  pinMode(PIN_A, OUTPUT);
  digitalWrite(PIN_A, HIGH);
  pinMode(PIN_B, OUTPUT);
  digitalWrite(PIN_B, LOW);
}

bool onPowerStatePava(const String &deviceId, bool &state) {
  if (state) {
    Serial.println("Disparando pulso...");
    encenderOpto();
    pressing = true;
    pressStartTime = millis();
  }
  return true;
}

void setup() {
  apagarOpto(); // Lo primero que hace al milisegundo de prender es apagar todo
  Serial.begin(115200);

  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println("\nWi-Fi conectado!");

  SinricProSwitch& pavaSwitch = SinricPro[SWITCH_ID_PAVA];
  pavaSwitch.onPowerState(onPowerStatePava);
  SinricPro.begin(APP_KEY, APP_SECRET);
}

void loop() {
  SinricPro.handle();

  if (pressing && (millis() - pressStartTime >= PULSE_DURATION_MS)) {
    apagarOpto();
    pressing = false;
    Serial.println("Pulso terminado.");

    SinricProSwitch& pavaSwitch = SinricPro[SWITCH_ID_PAVA];
    pavaSwitch.sendPowerStateEvent(false);
  }
}
