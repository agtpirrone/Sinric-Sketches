#ifdef ENABLE_DEBUG
   #define DEBUG_ESP_PORT Serial
   #define NODEBUG_WEBSOCKETS
   #define NDEBUG
#endif 

#include <Arduino.h>
#if defined(ESP8266)
  #include <ESP8266WiFi.h>
#elif defined(ESP32) || defined(ARDUINO_ARCH_RP2040)
  #include <WiFi.h>
#endif

#include "SinricPro.h"
#include "SinricProSwitch.h"

#define WIFI_SSID         "TU_WIFI"
#define WIFI_PASS         "TU_CLAVE_WIFI"
#define APP_KEY           "TU_APP_KEY"
#define APP_SECRET        "TU_APP_SECRET"

#define SWITCH_ID_1       "TU_SWITCH_ID"
#define RELAYPIN_1        14

#define BAUD_RATE         115200

// Tiempo máximo de riego continuo en milisegundos (60000 ms = 60 segundos)
const unsigned long MAX_RUN_TIME_MS = 60000; 

bool pumpRunning = false;
unsigned long pumpStartTime = 0;

// Función centralizada para prender/apagar el relé de 5V de forma limpia
void setRelayHardware(bool turnOn) {
  if (turnOn) {
    pinMode(RELAYPIN_1, OUTPUT);
    digitalWrite(RELAYPIN_1, LOW);
    pumpRunning = true;
    pumpStartTime = millis();
  } else {
    pinMode(RELAYPIN_1, INPUT);
    pumpRunning = false;
  }
}

bool onPowerState1(const String &deviceId, bool &state) {
  Serial.printf("Bomba %s\r\n", state ? "ENCENDIDA" : "APAGADA");
  setRelayHardware(state);
  return true;
}

void setupWiFi() {
  Serial.printf("\r\n[Wifi]: Conectando");

  #if defined(ESP8266)
    WiFi.setSleepMode(WIFI_NONE_SLEEP); 
    WiFi.setAutoReconnect(true);
  #elif defined(ESP32)
    WiFi.setSleep(false); 
    WiFi.setAutoReconnect(true);
  #endif

  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    Serial.printf(".");
    delay(250);
  }

  Serial.printf(" conectado!\r\n[WiFi]: IP: %s\r\n", WiFi.localIP().toString().c_str());
}

void setupSinricPro() {
  // Asegura que arranque APAGADO al encender o reiniciar el NodeMCU
  setRelayHardware(false);
    
  SinricProSwitch& mySwitch1 = SinricPro[SWITCH_ID_1];
  mySwitch1.onPowerState(onPowerState1);
  
  SinricPro.onConnected([](){ Serial.printf("Conectado a SinricPro\r\n"); }); 
  SinricPro.onDisconnected([](){ Serial.printf("Desconectado de SinricPro\r\n"); });
  SinricPro.begin(APP_KEY, APP_SECRET);
}

void setup() {
  Serial.begin(BAUD_RATE); Serial.printf("\r\n\r\n");
  setupWiFi();
  setupSinricPro();
}

void loop() {
  SinricPro.handle();

  // Corte automático de seguridad si supera el tiempo máximo
  if (pumpRunning && (millis() - pumpStartTime >= MAX_RUN_TIME_MS)) {
    Serial.println("Tiempo limite alcanzado: Apagando bomba por seguridad.");
    setRelayHardware(false);

    // Avisa a Sinric Pro y Google Home que el interruptor pasó a OFF
    SinricProSwitch& mySwitch1 = SinricPro[SWITCH_ID_1];
    mySwitch1.sendPowerStateEvent(false);
  }
}
