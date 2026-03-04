
#include "esp_sleep.h"
#include <Wire.h>
#include <MPU6050_light.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// ─── Configuration ────────────────────────────────────────────────────────
const char* WIFI_SSID  = "Wokwi-GUEST";
const char* WIFI_PASS  = "";

const char* BRIDGE_URL = "https://publicity-engineer-lesser-happy.trycloudflare.com";

const char* OPERATOR_ID      = "op1";
const unsigned long INTERVAL = 500; // ms entre chaque cycle d'envoi

// ─── Capteurs (5 × MPU-6050) ─────────────────────────────────────────────
// index 0 = cervical | 1 = haut_du_dos | 2 = lombaire | 3 = epaule_g | 4 = epaule_d
#define NUM_MPUS 5
#define uS_TO_S_FACTOR 1000000ULL
#define TIME_TO_SLEEP  10

const int AD0pin[NUM_MPUS] = { 16, 17, 18, 19, 23 };

MPU6050 mpu[NUM_MPUS] = {
  MPU6050(Wire), MPU6050(Wire), MPU6050(Wire),
  MPU6050(Wire), MPU6050(Wire),
};

float tabAccX[NUM_MPUS], tabAccY[NUM_MPUS], tabAccZ[NUM_MPUS];
float tabGyroX[NUM_MPUS], tabGyroY[NUM_MPUS], tabGyroZ[NUM_MPUS];

unsigned long previousMillis = 0;

// ─── Sélection d'un capteur via AD0 ──────────────────────────────────────
void SelectMPU(int selection) {
  for (int i = 0; i < NUM_MPUS; i++) {
    digitalWrite(AD0pin[i], i == selection ? LOW : HIGH);
  }
}

// ─── Lecture d'un capteur ────────────────────────────────────────────────
void readMPU(int index) {
  SelectMPU(index);
  tabAccX[index]  = mpu[index].getAccX()/ 16384.0;
  tabAccY[index]  = mpu[index].getAccY()/ 16384.0;
  tabAccZ[index]  = mpu[index].getAccZ()/ 16384.0;
  tabGyroX[index] = mpu[index].getGyroX()/ 131.0;
  tabGyroY[index] = mpu[index].getGyroY()/ 131.0;
  tabGyroZ[index] = mpu[index].getGyroZ()/ 131.0; 
}

// ─── Noms des capteurs (ordre = index AD0) ───────────────────────────────
const char* SENSOR_NAMES[NUM_MPUS] = {
  "cervical", "haut_du_dos", "lombaire", "epaule_g", "epaule_d"
};

// ─── Envoi HTTP POST groupé (1 seul envoi pour les 5 capteurs) ───────────
void sendPosture() {

  StaticJsonDocument<1024> doc;
  doc["operatorId"] = OPERATOR_ID;

  for (int i = 0; i < NUM_MPUS; i++) {
    JsonObject s = doc.createNestedObject(SENSOR_NAMES[i]);
    s["ax"] = tabAccX[i];
    s["ay"] = tabAccY[i];
    s["az"] = tabAccZ[i];
    s["gx"] = tabGyroX[i];
    s["gy"] = tabGyroY[i];
    s["gz"] = tabGyroZ[i];
  }

  sendToTopic("sensors/posture", doc);
}

// ─── Setup ───────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  Serial.println();

  Wire.begin(); // SDA=21, SCL=22 (défaut ESP32)

  // Broches AD0 en sortie, toutes HIGH (non sélectionnées)
  for (int i = 0; i < NUM_MPUS; i++) {
    pinMode(AD0pin[i], OUTPUT);
    digitalWrite(AD0pin[i], HIGH);
  }

  // Wi-Fi
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connexion Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.printf("\nWi-Fi connecté — IP : %s\n\n", WiFi.localIP().toString().c_str());

  // Initialisation + calibration MPU
  Serial.println("Initialisation des capteurs MPU-6050...");
  Serial.println("(calcOffsets est long en Wokwi, patience)");
  delay(500);
  for (int i = 0; i < NUM_MPUS; i++) {
    SelectMPU(i);
    byte status = mpu[i].begin();
    Serial.printf("MPU #%d : %s\n", i, status == 0 ? "OK" : "ERREUR");
    if (status == 0) {
      mpu[i].calcOffsets(true, true);
      Serial.printf("   → calibration MPU #%d terminée\n", i);
    }
  }
  Serial.println("\nInitialisation terminée. Envoi des données au bridge...\n");

  StaticJsonDocument<1024> doc;
  doc["debut"] = true;

  String json;
  serializeJson(doc, json);

  HTTPClient http;
  http.setTimeout(5000);
  http.begin(BRIDGE_URL);
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(json);

  if (code > 0) {
    Serial.printf("Payload combiné POST %d (%d bytes)\n", code, json.length());
    Serial.println(json); // affiche le JSON brut envoyé
  } else {
    Serial.printf("Erreur HTTP : %d\n", code);
  }
  http.end();

  previousMillis = millis();
}

// ─── Loop ────────────────────────────────────────────────────────────────
void loop() {
  // Mise à jour capteurs
  for (int i = 0; i < NUM_MPUS; i++) {
    SelectMPU(i);
    mpu[i].update();
  }

  // Lecture
  for (int i = 0; i < NUM_MPUS; i++) {
    readMPU(i);
  }

  // Envois
  sendPosture();
  sendTemperature();
  sendStatus();

  Serial.println("Passage en Deep Sleep 10s...");
  delay(1000);

  //esp_sleep_enable_timer_wakeup(TIME_TO_SLEEP * uS_TO_S_FACTOR);
  //esp_deep_sleep_start();
}

void sendToTopic(const char* topic, JsonDocument& doc) {

  doc["topic"] = topic;

  String json;
  serializeJson(doc, json);

  HTTPClient http;
  http.setTimeout(5000);
  http.begin(BRIDGE_URL);
  http.addHeader("Content-Type", "application/json");

  int code = http.POST(json);

  if (code > 0) {
    Serial.printf("[%s] POST %d\n", topic, code);
    Serial.println(json);
  } else {
    Serial.printf("[%s] Erreur HTTP : %d\n", topic, code);
  }

  http.end();
}

void sendTemperature() {

  StaticJsonDocument<256> doc;
  doc["operatorId"] = OPERATOR_ID;

  float temperature = mpu[0].getTemp();
  doc["temperature"] = temperature;

  sendToTopic("sensors/temperature", doc);
}

void sendStatus() {

  StaticJsonDocument<256> doc;
  doc["operatorId"] = OPERATOR_ID;
  doc["status"] = "up";

  sendToTopic("alerts/status", doc);
}