#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <MPU6050_light.h>
#include <Deneyap_OLED.h>
#include <Adafruit_MLX90614.h>

const char *WIFI_ADI = "SentiaCare";
const char *WIFI_SIFRE = "berat3760";
const char *PROFIL_URL = "http://192.168.4.2:8000/api/watch/profile";
const char *DUSME_URL = "http://192.168.4.2:8000/api/watch/dropped";

const int NABIZ_PIN = A3;
const int IVME_SDA = A2;
const int IVME_SCL = A4;
const int SICAKLIK_SDA = A0;
const int SICAKLIK_SCL = A1;

const int NABIZ_ORNEK_MS = 4;
const int NABIZ_OKUMA_SAYISI = 4;
const float DUSME_ESIK = 2.5;

const unsigned long PROFIL_ARALIK = 3000;
const unsigned long IVME_ARALIK = 20;
const unsigned long NABIZ_ARALIK = 1000;
const unsigned long SICAKLIK_ARALIK = 5000;
const unsigned long BILDIRIM_ARALIK = 3000;
const unsigned long UYARI_SURESI = 5000;

class NabizOlcer {
public:
  void ornekEkle(float mv, uint32_t simdi) {
    if (!basladi) {
      basladi = true;
      hizli = mv;
      yavas = mv;
      pencereZaman = simdi;
      sonAtis = simdi;
    }
    hizli += (mv - hizli) * 0.12f;
    yavas += (hizli - yavas) * 0.020f;
    float dalga = hizli - yavas;

    if (dalga > pencereMax) pencereMax = dalga;
    if (dalga < pencereMin) pencereMin = dalga;
    if (simdi - pencereZaman >= PENCERE_MS) {
      pencereZaman = simdi;
      maxlar[pencereSira] = pencereMax;
      minler[pencereSira] = pencereMin;
      pencereSira = (pencereSira + 1) % PENCERE_SAYISI;
      if (pencereDolu < PENCERE_SAYISI) pencereDolu++;
      pencereMax = -10000;
      pencereMin = 10000;
      esikleriHesapla();
    }

    if (simdi - sonAtis > ATIS_YOK_MS) {
      sifirla();
      sonAtis = simdi;
    }
    if (pencereDolu < PENCERE_SAYISI || genlik < GENLIK_MIN || genlik > GENLIK_MAX) {
      sifirla();
      return;
    }

    if (yukarida) {
      if (dalga < altEsik) yukarida = false;
      return;
    }
    if (dalga < ustEsik) return;
    yukarida = true;

    uint32_t aralik = simdi - sonAtis;
    if (ilkAtisVar && aralik < bekleme()) return;
    sonAtis = simdi;
    if (!ilkAtisVar) {
      ilkAtisVar = true;
      return;
    }
    if (aralik > ARALIK_MAX) {
      sifirla();
      ilkAtisVar = true;
      return;
    }
    araliklar[aralikSira] = aralik;
    aralikSira = (aralikSira + 1) % ARALIK_SAYISI;
    if (aralikDolu < ARALIK_SAYISI) aralikDolu++;
    bpmHesapla();
  }

  int bpm() const { return sonuc; }
  int sinyal() const { return (int)hizli; }
  int genlikMv() const { return (int)genlik; }

private:
  static const int PENCERE_SAYISI = 4;
  static const int ARALIK_SAYISI = 8;
  static const int ARALIK_MIN_ADET = 5;
  static const uint32_t PENCERE_MS = 500;
  static const uint32_t ATIS_YOK_MS = 2500;
  static const uint32_t ARALIK_MIN = 300;
  static const uint32_t ARALIK_MAX = 1500;
  static constexpr float GENLIK_MIN = 25;
  static constexpr float GENLIK_MAX = 2200;

  bool basladi = false;
  bool yukarida = false;
  bool ilkAtisVar = false;
  float hizli = 0;
  float yavas = 0;
  float pencereMax = -10000;
  float pencereMin = 10000;
  float maxlar[PENCERE_SAYISI] = {};
  float minler[PENCERE_SAYISI] = {};
  float ustEsik = 0;
  float altEsik = 0;
  uint32_t pencereZaman = 0;
  uint32_t sonAtis = 0;
  uint32_t araliklar[ARALIK_SAYISI] = {};
  int pencereSira = 0;
  int pencereDolu = 0;
  int aralikSira = 0;
  int aralikDolu = 0;
  volatile float genlik = 0;
  volatile int sonuc = 0;

  void sifirla() {
    ilkAtisVar = false;
    aralikDolu = 0;
    aralikSira = 0;
    sonuc = 0;
  }

  void esikleriHesapla() {
    float enUst = maxlar[0];
    float enAlt = minler[0];
    for (int i = 1; i < pencereDolu; i++) {
      if (maxlar[i] > enUst) enUst = maxlar[i];
      if (minler[i] < enAlt) enAlt = minler[i];
    }
    genlik = enUst - enAlt;
    ustEsik = enAlt + genlik * 0.65f;
    altEsik = enAlt + genlik * 0.45f;
  }

  uint32_t ortanca() const {
    uint32_t s[ARALIK_SAYISI];
    for (int i = 0; i < aralikDolu; i++) {
      int j = i;
      while (j > 0 && s[j - 1] > araliklar[i]) {
        s[j] = s[j - 1];
        j--;
      }
      s[j] = araliklar[i];
    }
    int orta = aralikDolu / 2;
    return aralikDolu % 2 ? s[orta] : (s[orta - 1] + s[orta]) / 2;
  }

  uint32_t bekleme() const {
    if (aralikDolu < ARALIK_MIN_ADET) return ARALIK_MIN;
    uint32_t yarim = ortanca() / 2;
    return yarim > ARALIK_MIN ? yarim : ARALIK_MIN;
  }

  void bpmHesapla() {
    if (aralikDolu < ARALIK_MIN_ADET) return;
    uint32_t orta = ortanca();
    uint32_t toplam = 0;
    int uyan = 0;
    for (int i = 0; i < aralikDolu; i++) {
      uint32_t fark = araliklar[i] > orta ? araliklar[i] - orta : orta - araliklar[i];
      if (fark * 5 <= orta) {
        toplam += araliklar[i];
        uyan++;
      }
    }
    sonuc = uyan * 4 >= aralikDolu * 3 ? (int)((60000UL * uyan + toplam / 2) / toplam) : 0;
  }
};

NabizOlcer nabiz;
OLED oled;
MPU6050 mpu(Wire);
Adafruit_MLX90614 mlx;

String ad;
String yas;
String kan;

bool profilHazir = false;
bool ivmeHazir = false;
bool sicaklikHazir = false;
bool uyariAcik = false;
bool bildirimBekliyor = false;

unsigned long profilZaman = 0;
unsigned long ivmeZaman = 0;
unsigned long nabizZaman = 0;
unsigned long sicaklikZaman = 0;
unsigned long bildirimZaman = 0;
unsigned long uyariZaman = 0;

void hattaGec(int sda, int scl) {
  Wire.end();
  Wire.begin(sda, scl);
}

void yaz(int satir, int sutun, String metin) {
  oled.setTextXY(satir, sutun);
  oled.putString(metin);
}

void nabizGorevi(void *) {
  TickType_t zaman = xTaskGetTickCount();
  for (;;) {
    uint32_t toplam = 0;
    for (int i = 0; i < NABIZ_OKUMA_SAYISI; i++) toplam += analogReadMilliVolts(NABIZ_PIN);
    nabiz.ornekEkle((float)toplam / NABIZ_OKUMA_SAYISI, millis());
    vTaskDelayUntil(&zaman, pdMS_TO_TICKS(NABIZ_ORNEK_MS));
  }
}

void nabziBaslat() {
  analogReadMilliVolts(NABIZ_PIN);
  bool tamam = xTaskCreate(nabizGorevi, "nabiz", 4096, NULL, 5, NULL) == pdPASS;
  Serial.println(tamam ? "Nabiz olcumu basladi" : "Nabiz olcumu baslatilamadi");
}

void anaEkraniCiz() {
  hattaGec(SDA, SCL);
  oled.clearDisplay();
  yaz(0, 0, ad);
  yaz(3, 1, "Nabiz: --");
  yaz(7, 1, "Yas:" + yas);
  yaz(7, 9, "Kan:" + kan);
  hattaGec(IVME_SDA, IVME_SCL);
}

void sensorleriBaslat() {
  hattaGec(SICAKLIK_SDA, SICAKLIK_SCL);
  sicaklikHazir = mlx.begin();
  Serial.println(sicaklikHazir ? "Sicaklik sensoru hazir" : "Sicaklik sensoru bulunamadi");

  hattaGec(IVME_SDA, IVME_SCL);
  ivmeHazir = mpu.begin(0, 2) == 0;
  if (ivmeHazir) {
    delay(500);
    mpu.calcOffsets();
  }
  Serial.println(ivmeHazir ? "Ivme sensoru hazir" : "Ivme sensoru bulunamadi");
}

void wifiBaslat() {
  WiFi.softAP(WIFI_ADI, WIFI_SIFRE);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_5dBm);
  Serial.print("AP IP adresi: ");
  Serial.println(WiFi.softAPIP());
}

void profiliAl() {
  if (profilHazir || millis() - profilZaman < PROFIL_ARALIK) return;
  profilZaman = millis();
  if (WiFi.softAPgetStationNum() == 0) return;

  HTTPClient http;
  http.setConnectTimeout(500);
  http.setTimeout(1000);
  http.begin(PROFIL_URL);
  int durum = http.GET();
  String json = durum == 200 ? http.getString() : "";
  http.end();

  JsonDocument doc;
  if (deserializeJson(doc, json) || doc["name"].isNull()) return;

  ad = doc["name"].as<String>();
  yas = doc["age"].as<String>();
  kan = doc["blood"].as<String>();
  profilHazir = true;
  Serial.println("Profil alindi");
  anaEkraniCiz();
}

void dusmeyiKontrolEt() {
  if (!ivmeHazir || !profilHazir || uyariAcik) return;
  if (millis() - ivmeZaman < IVME_ARALIK) return;
  ivmeZaman = millis();

  mpu.update();
  float x = mpu.getAccX();
  float y = mpu.getAccY();
  float z = mpu.getAccZ();
  if (sqrt(x * x + y * y + z * z) <= DUSME_ESIK) return;

  uyariAcik = true;
  uyariZaman = millis();
  bildirimBekliyor = true;
  bildirimZaman = millis() - BILDIRIM_ARALIK;
  hattaGec(SDA, SCL);
  oled.clearDisplay();
  yaz(4, 0, "DUSME ALGILANDI");
  hattaGec(IVME_SDA, IVME_SCL);
}

void dusmeyiBildir() {
  if (!bildirimBekliyor || millis() - bildirimZaman < BILDIRIM_ARALIK) return;

  HTTPClient http;
  http.setConnectTimeout(500);
  http.setTimeout(1000);
  http.begin(DUSME_URL);
  int durum = http.POST(ad + " dustu.");
  http.end();
  bildirimZaman = millis();

  bildirimBekliyor = durum != 200;
  Serial.println(bildirimBekliyor ? "Dusme bildirilemedi, tekrar denenecek" : "Dusme bildirildi");
}

void uyariyiKapat() {
  if (!uyariAcik || millis() - uyariZaman < UYARI_SURESI) return;
  uyariAcik = false;
  anaEkraniCiz();
}

void nabziGoster() {
  if (millis() - nabizZaman < NABIZ_ARALIK) return;
  nabizZaman = millis();

  int bpm = nabiz.bpm();
  Serial.printf("Sinyal: %d mV | Genlik: %d mV | BPM: %d\n", nabiz.sinyal(), nabiz.genlikMv(), bpm);

  if (!profilHazir || uyariAcik) return;
  hattaGec(SDA, SCL);
  yaz(3, 1, bpm > 0 ? "Nabiz: " + String(bpm) + "  " : String("Nabiz: --  "));
  hattaGec(IVME_SDA, IVME_SCL);
}

void sicakligiOku() {
  if (!sicaklikHazir || millis() - sicaklikZaman < SICAKLIK_ARALIK) return;
  sicaklikZaman = millis();

  hattaGec(SICAKLIK_SDA, SICAKLIK_SCL);
  float sicaklik = mlx.readObjectTempC();
  hattaGec(IVME_SDA, IVME_SCL);
  Serial.printf("Sicaklik: %.1f C\n", sicaklik);
}

void setup() {
  Serial.begin(115200);
  Wire.begin(SDA, SCL);
  oled.begin(0x78);
  oled.clearDisplay();
  yaz(3, 0, "Kalibre Ediliyor");

  sensorleriBaslat();
  wifiBaslat();
  nabziBaslat();

  hattaGec(SDA, SCL);
  oled.clearDisplay();
  yaz(3, 1, "Sistem Hazir");
  hattaGec(IVME_SDA, IVME_SCL);
}

void loop() {
  profiliAl();
  dusmeyiKontrolEt();
  dusmeyiBildir();
  uyariyiKapat();
  nabziGoster();
  sicakligiOku();
  delay(1);
}
