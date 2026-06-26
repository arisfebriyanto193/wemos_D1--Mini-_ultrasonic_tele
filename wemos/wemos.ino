#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include <WiFiManager.h> // Pastikan Anda sudah install library ini (by tzapu)
#include <LittleFS.h>    // Untuk menyimpan pengaturan/pesan ke memori internal (File System)

// ==========================================
// Konfigurasi Telegram
// ==========================================
String token = "8588164039:AAHhAYKG69077Ekp_-gqRVeOkucQPt_4X6w";
String chat_id = "8025486168"; // ID yang sudah dites di Python

// ==========================================
// Konfigurasi Pin Ultrasonik
// ==========================================
const int trigPin = D5;
const int echoPin = D6;

float FaktorKalibrasi = 1; // HARUS float agar bisa membaca angka desimal

// ==========================================
// Variabel Logika
// ==========================================
unsigned long lastSendTime = 0;
const unsigned long sendInterval = 15000; // 15 detik
bool isObjectDetected = false;

// Default pesan telegram yang bisa diubah via WiFiManager
char custom_pesan[100] = "Peringatan! Objek terdeteksi";

// Flag penanda apakah config harus disimpan (karena baru diganti)
bool shouldSaveConfig = false;

// Callback ketika ada perubahan dari portal web WiFiManager
void saveConfigCallback () {
  Serial.println("Ada perubahan konfigurasi dari Portal, harus disimpan.");
  shouldSaveConfig = true;
}

// Fungsi untuk membaca pesan tersimpan dari file sistem LittleFS
void loadConfig() {
  if (LittleFS.begin()) {
    if (LittleFS.exists("/config.txt")) {
      File configFile = LittleFS.open("/config.txt", "r");
      if (configFile) {
        String loadedPesan = configFile.readStringUntil('\n');
        loadedPesan.trim(); // Hapus whitespace / enter ekstra
        if (loadedPesan.length() > 0) {
          loadedPesan.toCharArray(custom_pesan, 100);
          Serial.println("Berhasil membaca pesan tersimpan: " + String(custom_pesan));
        }
        configFile.close();
      }
    }
  } else {
    Serial.println("Gagal mem-mount LittleFS.");
  }
}

// Fungsi untuk menyimpan pesan baru ke file sistem LittleFS
void saveConfig() {
  File configFile = LittleFS.open("/config.txt", "w");
  if (configFile) {
    configFile.println(custom_pesan);
    configFile.close();
  } else {
    Serial.println("Gagal membuka file config.txt untuk ditulis.");
  }
}

void setup() {
  Serial.begin(115200);
  
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  Serial.println("\nMemulai sistem...");

  // Load konfigurasi yang pernah disimpan sebelumnya (jika ada)
  loadConfig();

  // ==========================================
  // Konfigurasi WiFiManager
  // ==========================================
  WiFiManager wm;
  
  // Set callback saat form disave
  wm.setSaveConfigCallback(saveConfigCallback);

  // Tambah parameter form kustom ke portal (ID html, Label form, Nilai default, Panjang max)
  WiFiManagerParameter custom_pesan_param("pesan", "Teks Pesan Peringatan", custom_pesan, 100);
  wm.addParameter(&custom_pesan_param);

  Serial.println("Mencoba menyambung WiFi (atau membuka Access Point)...");
  
  // wm.autoConnect akan:
  // 1. Mencoba connect ke WiFi yang terakhir disimpan.
  // 2. Jika gagal/tidak ada, dia akan memancarkan WiFi AP bernama "Sensor-Anti-Maling" (tanpa password)
  if (!wm.autoConnect("Sensor-Anti-Maling")) {
    Serial.println("Gagal terhubung dan hit timeout.");
    delay(3000);
    ESP.restart(); // Restart dan coba konek lagi
  }

  Serial.println("\n✅ Terhubung ke WiFi!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  // Ambil nilai terbaru dari web portal jika pengguna tadi merubahnya
  strcpy(custom_pesan, custom_pesan_param.getValue());

  // Simpan nilai tersebut ke memori internal supaya tidak hilang saat Wemos mati
  if (shouldSaveConfig) {
    saveConfig();
    Serial.println("Config (Pesan Peringatan) baru berhasil disimpan.");
  }
}

void loop() {
  // 1. Mengukur jarak ultrasonik
  long duration, distance;
  
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  
  duration = pulseIn(echoPin, HIGH);
  distance = duration * 0.034 / 2;
 

  int hasil = round(distance + FaktorKalibrasi);

  Serial.print("Raw: ");
  Serial.print(distance);
  Serial.println(" cm");

  Serial.print(" Hasil: ");
  Serial.print(hasil);
  Serial.println(" cm");

  // 2. Logika Deteksi Jarak & Interval Pesan
  // Menggunakan 'hasil' (yang sudah dikalibrasi) sebagai penentu logika
  if (hasil <= 15 && hasil > 0) {
    unsigned long currentTime = millis();
    
    if (!isObjectDetected || (currentTime - lastSendTime >= sendInterval)) {
      // Gabungkan teks custom dari WiFiManager dengan jarak saat ini
      String pesan = String(custom_pesan) + " (Jarak: " + String(hasil) + " cm)";
      kirim_pesan_telegram(pesan);
      
      lastSendTime = currentTime;
      isObjectDetected = true;
    }
  } else {
    if (isObjectDetected) {
      Serial.println("✅ Objek sudah menjauh. Mereset status sensor.");
      isObjectDetected = false;
    }
  }

  delay(500); // Delay sebelum membaca jarak lagi
}

// ==========================================
// Fungsi Kirim Pesan Telegram
// ==========================================
void kirim_pesan_telegram(String text) {
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure(); 
    
    HTTPClient https;
    String url = "https://api.telegram.org/bot" + token + "/sendMessage?chat_id=" + chat_id + "&text=" + urlEncode(text);
    
    Serial.println("📤 Mengirim pesan ke Telegram: " + text);
    
    if (https.begin(client, url)) {
      int httpCode = https.GET(); 
      
      if (httpCode > 0) {
        Serial.printf("Response Code: %d\n", httpCode);
      } else {
        Serial.printf("❌ Gagal mengirim pesan, error: %s\n", https.errorToString(httpCode).c_str());
      }
      https.end();
    } else {
      Serial.println("❌ Gagal terhubung ke server Telegram.");
    }
  } else {
    Serial.println("⚠️ WiFi tidak terhubung.");
  }
}

// ==========================================
// Fungsi Encode Spasi ke URL Format
// ==========================================
String urlEncode(String str) {
  String encodedString = "";
  char c;
  char code0;
  char code1;
  for (int i = 0; i < str.length(); i++) {
    c = str.charAt(i);
    if (c == ' ') {
      encodedString += "+";
    } else if (isalnum(c)) {
      encodedString += c;
    } else {
      code1 = (c & 0xf) + '0';
      if ((c & 0xf) > 9) {
        code1 = (c & 0xf) - 10 + 'A';
      }
      c = (c >> 4) & 0xf;
      code0 = c + '0';
      if (c > 9) {
        code0 = c - 10 + 'A';
      }
      encodedString += '%';
      encodedString += code0;
      encodedString += code1;
    }
    yield();
  }
  return encodedString;
}
