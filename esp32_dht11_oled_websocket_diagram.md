# Dokumentasi Sistem: ESP32 + DHT11 + OLED + WebSocket (FreeRTOS)

Dokumen ini menjelaskan arsitektur program sebelumnya: diagram blok (struktur hardware dan pembagian task per core), flowchart (alur logika program), serta penjelasan tiap bagian.

## 1. Diagram Blok

Diagram ini menunjukkan koneksi fisik DHT11 dan OLED ke ESP32, pembagian 4 task FreeRTOS ke dua core, struct data bersama yang dilindungi mutex di tengah sebagai penghubung antar task, serta jalur ESP32 ke server lewat WiFi.

```mermaid
graph TD
    DHT["DHT11<br/>Sensor Suhu dan Humidity"]
    OLED["OLED SSD1306<br/>128x64 I2C"]

    subgraph ESP32["ESP32 - Dual Core"]
        subgraph C0["Core 0"]
            TWD["Task WiFi Watchdog"]
            TWS["Task WebSocket<br/>loop + sendTXT"]
        end
        subgraph C1["Core 1"]
            TDHT["Task Baca DHT11<br/>tiap 2 detik"]
            TOLED["Task Update OLED<br/>tiap 500ms"]
        end
        SHARED[("SensorData_t<br/>+ Mutex")]
    end

    WIFI["WiFi Router"]
    SERVER["WebSocket Server<br/>server-mqtt-js.qbyte.web.id"]

    DHT -->|"GPIO 4"| TDHT
    TOLED -->|"I2C 21/22"| OLED
    TDHT -->|tulis| SHARED
    SHARED -->|baca| TOLED
    SHARED -->|"baca/tulis status"| TWS
    TWD -.->|"cek dan reconnect"| WIFI
    TWS ==>|"WSS port 443"| SERVER
    ESP32 ==> WIFI
    WIFI ==> SERVER

    classDef core0 fill:#dbeafe,stroke:#1d4ed8,color:#1e3a8a
    classDef core1 fill:#fef3c7,stroke:#d97706,color:#78350f
    classDef shared fill:#ede9fe,stroke:#6d28d9,color:#4c1d95
    classDef external fill:#dcfce7,stroke:#15803d,color:#14532d

    class TWD,TWS core0
    class TDHT,TOLED core1
    class SHARED shared
    class WIFI,SERVER external
```

## 2. Flowchart Program

Flowchart ini menunjukkan urutan inisialisasi di `setup()`, lalu percabangan ke 4 task yang berjalan paralel selamanya setelah `loop()` bawaan Arduino menghapus dirinya sendiri.

```mermaid
flowchart TD
    START(["Power On"]) --> I1["Serial.begin"]
    I1 --> I2["dht.begin"]
    I2 --> I3["Wire.begin + display.begin"]
    I3 --> I4["WiFi.begin<br/>tunggu sampai WL_CONNECTED"]
    I4 --> I5["webSocket.beginSSL + onEvent"]
    I5 --> I6["xTaskCreatePinnedToCore x4"]
    I6 --> I7["vTaskDelete<br/>loopTask berhenti"]

    I6 -.-> TASK1
    I6 -.-> TASK2
    I6 -.-> TASK3
    I6 -.-> TASK4

    subgraph TASK1["Task: WiFi Watchdog"]
        W1{"WiFi terkoneksi?"}
        W1 -->|Tidak| W2["WiFi.reconnect"]
        W1 -->|Ya| W3["delay 5 detik"]
        W2 --> W3
        W3 --> W1
    end

    subgraph TASK2["Task: WebSocket"]
        S1["webSocket.loop"] --> S2{"Interval kirim<br/>3 detik tercapai?"}
        S2 -->|Tidak| S5["delay 10 ms"]
        S2 -->|Ya| S3{"Terkoneksi dan<br/>data valid?"}
        S3 -->|Ya| S4["sendTXT suhu dan humidity"]
        S3 -->|Tidak| S5
        S4 --> S5
        S5 --> S1
    end

    subgraph TASK3["Task: Baca DHT11"]
        D1["readTemperature dan<br/>readHumidity"] --> D2{"Hasil valid?"}
        D2 -->|Ya| D3["Simpan ke struct<br/>dengan mutex"]
        D2 -->|Tidak| D4["Print warning,<br/>data lama dipakai"]
        D3 --> D5["delay 2 detik"]
        D4 --> D5
        D5 --> D1
    end

    subgraph TASK4["Task: Update OLED"]
        O1["Ambil data dari struct<br/>dengan mutex"] --> O2{"Data valid?"}
        O2 -->|Ya| O3["Tampilkan suhu<br/>dan humidity"]
        O2 -->|Tidak| O4["Tampilkan pesan<br/>membaca sensor"]
        O3 --> O5["Tampilkan status<br/>WiFi/WebSocket"]
        O4 --> O5
        O5 --> O6["display.display"]
        O6 --> O7["delay 500 ms"]
        O7 --> O1
    end
```

## 3. Penjelasan Program

### Inisialisasi (Setup)

Saat boot, `setup()` berjalan berurutan: membuka Serial untuk debugging, menginisialisasi DHT11 lewat `dht.begin()`, lalu I2C dan OLED lewat `Wire.begin()` dan `display.begin()`. Koneksi WiFi dilakukan secara blocking, program menunggu sampai `WiFi.status()` bernilai `WL_CONNECTED` sebelum lanjut. Setelah itu WebSocket diinisialisasi dengan `beginSSL()` dan handler event didaftarkan lewat `onEvent()`. Tahap terakhir adalah membuat 4 task lewat `xTaskCreatePinnedToCore()`, lalu `loop()` bawaan Arduino langsung menghapus dirinya sendiri dengan `vTaskDelete(NULL)` karena semua kerja selanjutnya ditangani task-task tersebut.

### Task WiFi Watchdog (Core 0)

Task ini hanya mengecek `WiFi.status()` tiap 5 detik dan memanggil `WiFi.reconnect()` kalau putus. Task ini dipisah dari WebSocket karena reconnect WiFi ada di layer berbeda dari reconnect WebSocket. `WebSocketsClient` sudah bisa auto-reconnect sendiri selama WiFi-nya masih hidup, tapi kalau WiFi itu sendiri yang mati, perlu ada yang aktif memantau dan memicu reconnect di level WiFi.

### Task WebSocket (Core 0, prioritas tertinggi)

Task ini menjalankan `webSocket.loop()` di tiap iterasi (delay 10ms) supaya koneksi tetap responsif, dan tiap 3 detik mengecek data sensor terbaru lewat mutex lalu mengirim lewat `sendTXT()` kalau koneksi aktif dan data valid. Loop dan pengiriman data sengaja digabung dalam satu task karena `WebSocketsClient` mengakses koneksi TCP/SSL yang sama, kalau dipanggil dari dua task berbeda secara bersamaan ada risiko race condition di level library yang sulit dilacak.

### Task Baca DHT11 (Core 1)

DHT11 dibaca tiap 2 detik karena sensor ini secara fisik hanya sanggup memberi pembacaan baru sekitar 1 detik sekali. Protokolnya berbasis bit-banging satu kabel yang sensitif terhadap timing, kalau task lain menyela di tengah pembacaan, hasilnya bisa gagal (`NaN`). Karena itu ada pengecekan `isnan()` setelah baca, kalau gagal program hanya mencetak warning dan mencoba lagi di siklus berikutnya, data lama di struct tetap dipakai sampai ada pembacaan baru yang berhasil.

### Task Update OLED (Core 1)

Task ini membaca data dari struct bersama tiap 500ms dan menggambar ulang layar: judul, nilai suhu (font besar), humidity, serta status koneksi WebSocket di baris paling bawah. Interval 500ms dipilih supaya tampilan terasa responsif tanpa terlalu sering menulis ke I2C.

### Sinkronisasi Data dengan Mutex

Struct `SensorData_t` (suhu, humidity, status valid, status koneksi WS) diakses oleh 3 task berbeda: ditulis oleh task DHT, dibaca oleh task OLED dan task WebSocket. Tanpa proteksi, ada kemungkinan satu task membaca struct di tengah-tengah task lain menulisnya, menghasilkan data setengah-update. `xSemaphoreCreateMutex()` memastikan hanya satu task yang bisa mengakses struct di satu waktu, tiap akses dibungkus `xSemaphoreTake()`/`xSemaphoreGive()` yang durasinya sangat singkat sehingga tidak menimbulkan bottleneck berarti.

### Pembagian Core

Task WiFi Watchdog dan WebSocket ditempatkan di Core 0 karena keduanya berurusan dengan jaringan, sementara stack WiFi internal ESP32 juga banyak berjalan di Core 0. Task DHT dan OLED ditempatkan di Core 1 supaya pembacaan sensor yang timing-sensitive tidak terganggu oleh aktivitas jaringan yang lebih sering terjadi.
