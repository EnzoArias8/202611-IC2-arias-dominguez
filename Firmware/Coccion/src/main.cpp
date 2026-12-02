#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <max6675.h>

const char* ssid = "Personal-CARINA -2.4Ghz";
const char* password = "22715891CG";
IPAddress mqtt_server(192, 168, 0, 84);
const int mqtt_port = 1883;

WiFiClient espClient;
PubSubClient client(espClient);

// Sensores
#define GAS_PIN 32
MAX6675 thermocouple(18, 5, 19); // CLK, CS, DO

const int GAS_SAMPLES = 10;
const int GAS_NOISE_FLOOR = 10;

const unsigned long PUBLISH_INTERVAL_MS = 5000;
const unsigned long WIFI_CONNECT_TIMEOUT_MS = 15000;
const unsigned long RECONNECT_MIN_BACKOFF_MS = 5000;
const unsigned long RECONNECT_MAX_BACKOFF_MS = 30000;

unsigned long lastMsg = 0;
unsigned long lastReconnectAttempt = 0;
unsigned long reconnectBackoff = RECONNECT_MIN_BACKOFF_MS;

int readGasAverage() {
  long total = 0;

  for (int i = 0; i < GAS_SAMPLES; i++) {
    total += analogRead(GAS_PIN);
    delay(20);
  }

  int promedio = total / GAS_SAMPLES;

  // Filtro simple para evitar ruido del sensor MQ en estado de reposo.
  if (promedio < GAS_NOISE_FLOOR) {
    promedio = 0;
  }

  return promedio;
}

void connectWiFiWithTimeout() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start) < WIFI_CONNECT_TIMEOUT_MS) {
    Serial.println("Esperando conexion WiFi...");
    delay(500);
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi conectado. IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Timeout WiFi inicial; se reintentara en loop().");
  }
}

bool tryReconnect() {
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
    return false;
  }

  char clientId[32];
  snprintf(clientId, sizeof(clientId), "NodoCoccion-%04X", (unsigned int)random(0xffff));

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
  Serial.println("Iniciando nodo de coccion...");
  connectWiFiWithTimeout();

  client.setServer(mqtt_server, mqtt_port);
  delay(500); // Estabilizar el chip MAX6675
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

    int valorGasRaw = readGasAverage();
    int valorGas = constrain((valorGasRaw * 100) / 4095, 0, 100);
    float tempIndustrial = thermocouple.readCelsius();

    char gasPayload[8];
    snprintf(gasPayload, sizeof(gasPayload), "%d", valorGas);
    Serial.printf("Coccion -> Gas: %s%%\n", gasPayload);
    client.publish("proyecto/gas", gasPayload);

    if (isnan(tempIndustrial) || tempIndustrial <= 0.0f) {
      Serial.printf("Coccion -> Lectura MAX6675 invalida (%.2f C). Revisar termopar y conexiones CLK=18, CS=5, DO=19\n", tempIndustrial);
    } else {
      char tempPayload[16];
      snprintf(tempPayload, sizeof(tempPayload), "%.2f", tempIndustrial);
      Serial.printf("Coccion -> Horno: %s°C\n", tempPayload);
      bool publicado = client.publish("proyecto/temperatura_industrial", tempPayload);
      Serial.printf("MQTT temperatura: %s (conectado: %s)\n",
                    publicado ? "publicada" : "fallo",
                    client.connected() ? "si" : "no");
    }
  }
}
