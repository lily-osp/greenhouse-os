/******************************************************************************
 * Greenhouse OS - Unified IoT Firmware
 * Supports: 2-Relay & 4-Relay Hardware Types
 * Standard: 1x Analog, 1x DHT, 1x I2C Expansion
 * Features: SSL, Persistence, Autonomous Edge Logic
 * Author: Gemini CLI (IoT Architect)
 ******************************************************************************/

#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <LittleFS.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_BME280.h>
#include "Adafruit_MQTT.h"
#include "Adafruit_MQTT_Client.h"
#include "secrets.h"

/************************* HARDWARE SELECTION ********************************/
//#define DEVICE_TYPE_2_RELAY   // Uncomment for 2-relay node
#define DEVICE_TYPE_4_RELAY     // Uncomment for 4-relay hub

/************************* FUNCTIONAL TOGGLES ********************************/
#define ENABLE_SENSORS          // Comment to disable all sensors (DHT, Analog, I2C)
#define ENABLE_ACTUATORS        // Comment to disable all relays

#ifdef DEVICE_TYPE_2_RELAY
  const int NUM_RELAYS = 2;
  const int RELAY_PINS[] = {14, 12}; // D5, D6
#else
  const int NUM_RELAYS = 4;
  const int RELAY_PINS[] = {14, 12, 13, 15}; // D5, D6, D7, D8
#endif

/************************* STANDARDIZED PINOUT *******************************/
#define DHTPIN 2       // D4
#define ANALOG_PIN A0  // A0
#define I2C_SDA 4      // D2
#define I2C_SCL 5      // D1

/************************* OBJECTS & STATE ***********************************/
#ifdef ENABLE_SENSORS
  DHT dht(DHTPIN, DHT22);
  Adafruit_BME280 bme;
  bool hasBME = false;
#endif

WiFiClientSecure client;
Adafruit_MQTT_Client mqtt(&client, AIO_SERVER, AIO_SERVERPORT, AIO_USERNAME, AIO_KEY);

struct Config {
  bool autoMode;
  int threshold;
  bool relayStates[4];
} config;

// MQTT Feeds
#ifdef ENABLE_SENSORS
  Adafruit_MQTT_Publish temp_pub = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/" FEED_TEMP_NAME);
  Adafruit_MQTT_Publish hum_pub = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/" FEED_HUM_NAME);
  Adafruit_MQTT_Publish ana_pub = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/" FEED_ANALOG_NAME);
#endif

#ifdef ENABLE_ACTUATORS
  Adafruit_MQTT_Subscribe* relay_subs[4];
  Adafruit_MQTT_Subscribe auto_sub = Adafruit_MQTT_Subscribe(&mqtt, AIO_USERNAME "/feeds/" FEED_AUTO_MODE_NAME);
#endif

/************************* CORE LOGIC ****************************************/

void saveConfig() {
  File f = LittleFS.open("/config.bin", "w");
  if (f) { f.write((uint8_t*)&config, sizeof(Config)); f.close(); }
}

void loadConfig() {
  if (LittleFS.exists("/config.bin")) {
    File f = LittleFS.open("/config.bin", "r");
    f.read((uint8_t*)&config, sizeof(Config));
    f.close();
  } else {
    config = {true, 400, {false, false, false, false}};
  }
}

void setup() {
  Serial.begin(115200);
  LittleFS.begin();
  loadConfig();
  
  #ifdef ENABLE_ACTUATORS
    for(int i=0; i<NUM_RELAYS; i++) {
      pinMode(RELAY_PINS[i], OUTPUT);
      digitalWrite(RELAY_PINS[i], config.relayStates[i] ? LOW : HIGH);
    }
  #endif

  #ifdef ENABLE_SENSORS
    dht.begin();
    Wire.begin(I2C_SDA, I2C_SCL);
    if (bme.begin(0x76) || bme.begin(0x77)) hasBME = true;
  #endif

  client.setInsecure();
  WiFi.begin(WLAN_SSID, WLAN_PASS);

  #ifdef ENABLE_ACTUATORS
    // Subscribe dynamically based on hardware type
    relay_subs[0] = new Adafruit_MQTT_Subscribe(&mqtt, AIO_USERNAME "/feeds/" FEED_RELAY1_NAME);
    relay_subs[1] = new Adafruit_MQTT_Subscribe(&mqtt, AIO_USERNAME "/feeds/" FEED_RELAY2_NAME);
    if (NUM_RELAYS == 4) {
      relay_subs[2] = new Adafruit_MQTT_Subscribe(&mqtt, AIO_USERNAME "/feeds/" FEED_RELAY3_NAME);
      relay_subs[3] = new Adafruit_MQTT_Subscribe(&mqtt, AIO_USERNAME "/feeds/" FEED_RELAY4_NAME);
    }

    for(int i=0; i<NUM_RELAYS; i++) mqtt.subscribe(relay_subs[i]);
    mqtt.subscribe(&auto_sub);
  #endif
}

void loop() {
  if (!mqtt.connected()) {
    if (mqtt.connect() != 0) mqtt.disconnect();
  }

  // 1. Unified Sensing & Autonomous Logic
  #ifdef ENABLE_SENSORS
    float t = hasBME ? bme.readTemperature() : dht.readTemperature();
    float h = hasBME ? bme.readHumidity() : dht.readHumidity();
    int a = analogRead(ANALOG_PIN);

    #ifdef ENABLE_ACTUATORS
      if (config.autoMode) {
        if (a < config.threshold && !config.relayStates[0]) {
          config.relayStates[0] = true;
          digitalWrite(RELAY_PINS[0], LOW);
          saveConfig();
        } else if (a > (config.threshold + 50) && config.relayStates[0]) {
          config.relayStates[0] = false;
          digitalWrite(RELAY_PINS[0], HIGH);
          saveConfig();
        }
      }
    #endif

    static unsigned long lastPub = 0;
    if (millis() - lastPub > 60000) {
      lastPub = millis();
      if (!isnan(t)) {
        temp_pub.publish(t);
        hum_pub.publish(h);
        ana_pub.publish(a);
      }
    }
  #endif

  // 2. Command Handling
  #ifdef ENABLE_ACTUATORS
    Adafruit_MQTT_Subscribe *sub;
    while ((sub = mqtt.readSubscription(500))) {
      if (sub == &auto_sub) {
        config.autoMode = (strcmp((char *)auto_sub.lastread, "ON") == 0);
        saveConfig();
      }
      for(int i=0; i<NUM_RELAYS; i++) {
        if (sub == relay_subs[i]) {
          config.relayStates[i] = (strcmp((char *)relay_subs[i]->lastread, "ON") == 0);
          digitalWrite(RELAY_PINS[i], config.relayStates[i] ? LOW : HIGH);
          saveConfig();
        }
      }
    }
  #endif

  static unsigned long lastPing = 0;
  if (millis() - lastPing > 30000) {
    lastPing = millis();
    if (!mqtt.ping()) mqtt.disconnect();
  }
}
