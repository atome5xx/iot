/**
 * ManyMPU.ino — SmartPosture ESP32
 *
 * Sélection des capteurs : broches AD0 (GPIO 16/17/18/19/23)
 *   AD0 = LOW  → adresse I²C 0x68 (capteur sélectionné)
 *   AD0 = HIGH → adresse I²C 0x69 (capteur non sélectionné)
 *
 * Transport : HTTP POST vers bridge.js
 *
 * 📋 Instructions :
 *   1. Lancer le bridge : cd gateway && npm start
 *   2. Exposer via Cloudflare : npx cloudflared tunnel --url http://localhost:8081
 *      → mettre l'URL dans BRIDGE_URL ci-dessous
 *   3. Lancer la simulation Wokwi
 *
 * 📦 Bibliothèques requises :
 *   - MPU6050_light  (rfetick)
 *   - ArduinoJson
 */

#include <Wire.h>
#include <MPU6050_light.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// ─── Configuration ────────────────────────────────────────────────────────
const char* WIFI_SSID  = "Wokwi-GUEST";
const char* WIFI_PASS  = "";

const char* BRIDGE_URL = "https://fridge-nashville-beats-ringtone.trycloudflare.com/data";

const char* OPERATOR_ID      = "op1";
const unsigned long INTERVAL = 500; // ms entre chaque cycle d'envoi

// ─── Capteurs (5 × MPU-6050) ─────────────────────────────────────────────
// index 0 = cervical | 1 = haut_du_dos | 2 = lombaire | 3 = epaule_g | 4 = epaule_d
#define NUM_MPUS 5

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
  tabAccX[index]  = mpu[index].getAccX();
  tabAccY[index]  = mpu[index].getAccY();
  tabAccZ[index]  = mpu[index].getAccZ();
  tabGyroX[index] = mpu[index].getGyroX();
  tabGyroY[index] = mpu[index].getGyroY();
  tabGyroZ[index] = mpu[index].getGyroZ();
}

// ─── Noms des capteurs (ordre = index AD0) ───────────────────────────────
const char* SENSOR_NAMES[NUM_MPUS] = {
  "cervical", "haut_du_dos", "lombaire", "epaule_g", "epaule_d"
};

// ─── Envoi HTTP POST groupé (1 seul envoi pour les 5 capteurs) ───────────
void sendAll() {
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

  String json;
  serializeJson(doc, json);

  HTTPClient http;
  http.setTimeout(5000);
  http.begin(BRIDGE_URL);
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(json);

  if (code > 0) {
    Serial.printf("✅ Payload combiné POST %d (%d bytes)\n", code, json.length());
    Serial.println(json); // affiche le JSON brut envoyé
  } else {
    Serial.printf("❌ Erreur HTTP : %d\n", code);
  }
  http.end();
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
  Serial.print("📶 Connexion Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.printf("\n✅ Wi-Fi connecté — IP : %s\n\n", WiFi.localIP().toString().c_str());

  // Initialisation + calibration MPU
  Serial.println("Initialisation des capteurs MPU-6050...");
  Serial.println("(calcOffsets est long en Wokwi, patience)");
  delay(500);
  for (int i = 0; i < NUM_MPUS; i++) {
    SelectMPU(i);
    byte status = mpu[i].begin();
    Serial.printf("MPU #%d : %s\n", i, status == 0 ? "OK" : "❌ ERREUR");
    if (status == 0) {
      mpu[i].calcOffsets(true, true);
      Serial.printf("   → calibration MPU #%d terminée\n", i);
    }
  }
  Serial.println("\nInitialisation terminée. Envoi des données au bridge...\n");

  previousMillis = millis();
}

// ─── Loop ────────────────────────────────────────────────────────────────
void loop() {
  // Mise à jour continue des capteurs (nécessaire pour la lib)
  for (int i = 0; i < NUM_MPUS; i++) {
    SelectMPU(i);
    mpu[i].update();
  }

  unsigned long now = millis();
  if (now - previousMillis < INTERVAL) return;
  previousMillis = now;

  // Lecture de tous les capteurs puis un seul envoi groupé
  for (int i = 0; i < NUM_MPUS; i++) {
    readMPU(i);
  }
  sendAll();

  Serial.println("========================================");
}
