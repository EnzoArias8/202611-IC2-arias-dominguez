#if defined(ARDUINO)
#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <OneWire.h>
#include <DallasTemperature.h>

const char* ssid = "Personal-CARINA -2.4Ghz";
const char* password = "22715891CG";
IPAddress mqtt_server(192, 168, 0, 84);
const int mqtt_port = 1883;

WiFiClient espClient;
PubSubClient client(espClient);

// Sensores
#define ONE_WIRE_BUS 27
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

#define PUERTA_PIN 14

const unsigned long PUBLISH_INTERVAL_MS = 5000;
const unsigned long WIFI_CONNECT_TIMEOUT_MS = 15000;
const unsigned long RECONNECT_MIN_BACKOFF_MS = 5000;
const unsigned long RECONNECT_MAX_BACKOFF_MS = 30000;

unsigned long lastMsg = 0;
unsigned long lastReconnectAttempt = 0;
unsigned long reconnectBackoff = RECONNECT_MIN_BACKOFF_MS;

void connectWiFiWithTimeout() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start) < WIFI_CONNECT_TIMEOUT_MS) {
    delay(500);
  }
}

bool tryReconnect() {
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
    return false;
  }

  char clientId[32];
  snprintf(clientId, sizeof(clientId), "NodoCamara-%04X", (unsigned int)random(0xffff));

  if (client.connect(clientId)) {
    Serial.println("MQTT conectado.");
    reconnectBackoff = RECONNECT_MIN_BACKOFF_MS;
    return true;
  }

  Serial.printf("Error MQTT (estado %d); reintento en %lu ms\n", client.state(), reconnectBackoff);
  return false;
}

void setup() {
  Serial.begin(115200);
  sensors.begin();
  pinMode(PUERTA_PIN, INPUT_PULLUP);

  connectWiFiWithTimeout();
  client.setServer(mqtt_server, mqtt_port);
}

void loop() {
  unsigned long now = millis();

  if (!client.connected()) {
    if (now - lastReconnectAttempt >= reconnectBackoff) {
      lastReconnectAttempt = now;
      if (!tryReconnect()) {
        reconnectBackoff = min(reconnectBackoff * 2, RECONNECT_MAX_BACKOFF_MS);
      }
    }
    return;
  }

  client.loop();

  if (now - lastMsg >= PUBLISH_INTERVAL_MS) {
    lastMsg = now;

    sensors.requestTemperatures();
    float tempSumergible = sensors.getTempCByIndex(0);

    int estadoPuerta = digitalRead(PUERTA_PIN);
    const char* mensajePuerta = (estadoPuerta == LOW) ? "Cerrada" : "Abierta";

    char tempPayload[16];
    snprintf(tempPayload, sizeof(tempPayload), "%.2f", tempSumergible);

    Serial.printf("Camara -> Temp: %s°C | Puerta: %s\n", tempPayload, mensajePuerta);

    client.publish("proyecto/temperatura_sumergible", tempPayload);
    client.publish("proyecto/puerta", mensajePuerta);
  }
}
#endif
