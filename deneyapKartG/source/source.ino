#include <Wire.h>
#include <MPU6050_light.h>
#include <Deneyap_OLED.h>
#include <Adafruit_MLX90614.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <PulseSensorPlayground.h>

PulseSensorPlayground pulseSensor;



const int threshold = 3700;

unsigned long lastBeat = 0;
unsigned long beatInterval = 0;

bool beatDetected = false;

unsigned long pulseZaman = 0;
unsigned long mpuZaman = 0;
unsigned long httpZaman = 0;

bool saved = false;

Preferences prefs;

const int pulsePin = A4;



const char *ssid = "SentiaCare";
const char *password = "berat3760";

const char *fastapi_url = "http://192.168.4.2:8000/api/watch/profile";

#define sicaklikSDA A0
#define sicaklikSCL A1

OLED oled;
MPU6050 mpu(Wire); 
Adafruit_MLX90614 mlx = Adafruit_MLX90614();

void yaz(String metin) {
  oled.clearDisplay();
  oled.setTextXY(3, 1);
  oled.putString(metin);
}

void setup() {
  pulseSensor.analogInput(pulsePin);
  pulseSensor.setThreshold(threshold);
  pulseSensor.begin();

  analogReadResolution(12);
  pinMode(A5, INPUT);
  Serial.begin(115200);
  WiFi.softAP(ssid, password);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_5dBm);
  delay(200);

  IPAddress IP = WiFi.softAPIP();
  Serial.print("AP IP adresi: ");
  Serial.println(IP);

  Wire.begin(SDA, SCL);
  oled.begin(0x78);
  yaz("Kalibre Ediliyor");

  Wire.end();
  Wire.begin(A2, A3);

  mpu.begin();
  delay(500);
  mpu.calcOffsets();

  Wire.end();
  Wire.begin(sicaklikSDA, sicaklikSCL);
  mlx.begin();

  prefs.begin("watch", false);
  prefs.clear();
  prefs.end();

  Wire.end();
  Wire.begin(SDA, SCL);
  delay(1000);
  yaz("Sistem Hazir");
}

void loop() {
  if(millis() - httpZaman >= 800 && saved == false){
    httpZaman = millis();
  
    bool dropped = false;
    HTTPClient http;
    http.begin(fastapi_url);
    http.setTimeout(1500);
    http.GET();
    String json = http.getString();
    http.end();
  

  if (json.length() > 5){
    JsonDocument doc;
    deserializeJson(doc, json);
  }

  if (saved == false) {
    if(json != "{}" && json.length() > 0 ){
      prefs.begin("watch", false);
      prefs.putString("profile", json);
      prefs.end();
      Serial.println("JSON kaydedildi!");

      saved = true;
      oled.clearDisplay();
    }

  }

  // Kayıtlı JSON'u oku
  prefs.begin("watch", true);
  String savedData = prefs.getString("profile", "");
  prefs.end();

  // JSON içinden veri oku
  JsonDocument savedDoc;
  deserializeJson(savedDoc, savedData);
  const char* name = savedDoc["name"];
  const char* age = savedDoc["age"];
  const char* blood = savedDoc["blood"];
  
  if(savedDoc != "{}" && json.length() > 0 ){
  oled.setTextXY(0, 0);
  oled.putString(name);
  
  oled.setTextXY(7,1);
  oled.putString("Yas:");
  
  oled.setTextXY(7,5);
  oled.putString(age);

  oled.setTextXY(7,9);
  oled.putString("Kan:");

  oled.setTextXY(7,13);
  oled.putString(blood);
  }

  
  if (saved == true  && millis() - mpuZaman >= 200){
    mpuZaman = millis();
    Wire.end();
    Wire.begin(A2, A3);
    mpu.update();
    float ivme = sqrt(sq(mpu.getAccX()) + sq(mpu.getAccY()) + sq(mpu.getAccZ()));
    mpu.begin();
    if (ivme > 1.5 && saved == true ) {
      dropped = true;
    }
    if (dropped == true){
      Wire.end();
      Wire.begin(SDA, SCL);
      oled.clearDisplay();
      oled.setTextXY(4, 3);
      oled.putString("DUSME ALGILANDI");
      http.begin("http://192.168.4.2:8000/api/watch/dropped");
      const char* ad = savedDoc["name"] | "";
      String msg = String(ad) + " dustu.";
      http.POST(msg);
      delay(2000);
      oled.clearDisplay();
      }
    }
  }
  if(millis() - pulseZaman >= 5){
    pulseZaman = millis();
  
    Serial.print(" | Sample: ");
    Serial.print(pulseSensor.sawNewSample());

    Serial.print(" | BPM: ");
    Serial.println(pulseSensor.getBeatsPerMinute());
  }
}

