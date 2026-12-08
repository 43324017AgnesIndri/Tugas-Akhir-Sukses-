// config.h
// Semua pengaturan yang mungkin perlu diubah ada di sini.
// JANGAN di-upload ke GitHub setelah diisi password asli.

#pragma once

// ===== Wi-Fi =====
#define WIFI_SSID       "Redmi 10"
#define WIFI_PASSWORD   "Redmi10 2022"
// Dua nilai di atas adalah Wi-Fi AWAL / CADANGAN. Wi-Fi yang dipilih dari dashboard disimpan di memori
// ESP32 dan dipakai lebih dulu. Jika Wi-Fi tersimpan tidak terjangkau lagi, ESP32 mencoba Wi-Fi ini.

// ===== Ganti Wi-Fi dari dashboard =====
#define WIFI_COBA_MS            20000UL  // batas waktu terhubung ke Wi-Fi baru
#define WIFI_VERIFIKASI_MS      30000UL  // batas waktu menunggu broker MQTT lewat Wi-Fi baru
#define WIFI_STATUS_INTERVAL_MS 15000UL  // kirim status Wi-Fi ke dashboard
#define WIFI_SCAN_MAKS          8        // jumlah jaringan yang dikirim ke dashboard
#define WIFI_SCAN_TIMEOUT_MS    12000UL

// ===== MQTT =====
// Sementara (broker di PC ini): gunakan IP LAN PC yang menjalankan Mosquitto; jangan gunakan localhost/0.0.0.0.
// Nanti (broker online): isi dengan domain broker, lalu ubah MQTT_USE_TLS ke 1 dan MQTT_PORT ke 8883.
#define MQTT_HOST       "10.94.23.5"
#define MQTT_PORT       1883
#define MQTT_USER     "esp32"     // pengguna Mosquitto untuk ESP32 (kosongkan jika broker tanpa login)
#define MQTT_PASSWORD "andaliman2026esp"
#define MQTT_USE_TLS    0

// Harus SAMA dengan DEVICE_ID di .env.local dashboard (default dashboard: andaliman01)
#define DEVICE_ID       "andaliman01"

// ===== Pin ESP32 (SESUAIKAN dengan rangkaian) =====
#define PIN_DHT22           4       // DATA DHT22 3-pin (ubah sesuai wiring)
#define PIN_SDA             21      // LCD I2C
#define PIN_SCL             22

// Pemetaan relay sesuai wiring alat:
//   IN1 / K1 = mist maker, IN2 / K2 = fan, IN3 / K3 = buzzer, IN4 / K4 = kompresor
#define PIN_RELAY_MIST      25      // IN1 / K1
#define PIN_RELAY_FAN       26      // IN2 / K2
#define PIN_RELAY_BUZZER    27      // IN3 / K3
#define PIN_RELAY_KOMPRESOR 33      // IN4 / K4

// Modul relay 4 channel yang umum: AKTIF saat pin LOW (isi 1). Jika relay terbalik, isi 0.
#define RELAY_ACTIVE_LOW    1

// ===== LCD 16x2 I2C =====
// Library: "LiquidCrystal I2C" (Frank de Brabander). Alamat umum: 0x27 atau 0x3F.
// Isi 0 jika LCD belum terpasang.
#define USE_LCD             1
#define LCD_ADDR            0x27

// ===== Jam (NTP) =====
// Jam diambil dari internet lewat Wi-Fi, jadi Wi-Fi yang dipakai harus punya akses internet.
// Setelah sekali tersinkron, jam tetap berjalan sendiri walau Wi-Fi putus.
#define NTP_SERVER1         "pool.ntp.org"
#define NTP_SERVER2         "time.google.com"
#define TZ_OFFSET_SEC       (7 * 3600)   // WIB = UTC+7

// ===== Waktu =====
#define SENSOR_INTERVAL_MS   2000UL   // interval baca sensor; logika kontrol berjalan tiap loop
#define DATA_INTERVAL_MS     5000UL   // kirim suhu dan kelembapan ke MQTT
#define STATE_INTERVAL_MS   10000UL   // kirim status aktuator (juga dikirim saat berubah)
#define LCD_INTERVAL_MS      1000UL   // perbarui LCD (jam bertambah tiap detik)

// ===== Parameter kontrol =====
#define HIST_SUHU            1.0f     // histeresis suhu (°C)
#define HIST_LEMBAP          3.0f     // histeresis kelembapan (%)
// Jeda pengaman kompresor sebelum boleh menyala lagi (dan setelah ESP32 baru menyala).
// Nilai 30 detik mengikuti mockup dashboard. Untuk kompresor sungguhan, 180000 (3 menit) lebih aman.
#define KOMPRESOR_MIN_OFF_MS 30000UL
// Jumlah gagal baca sensor berturut-turut sebelum masuk mode SAFE otomatis (x SENSOR_INTERVAL_MS)
#define SENSOR_GAGAL_BATAS   5

// ===== Buzzer =====
// Alarm suhu/kelembapan di luar threshold atau kegagalan sensor yang menetap menunggu
// BUZZER_TUNDA_MS sebelum berbunyi.
// Buzzer otomatis diam setelah BUZZER_MAKS_MS; ini juga mencegah bunyi sesaat saat perangkat boot.
#define BUZZER_TUNDA_MS      60000UL
#define BUZZER_MAKS_MS      120000UL

// Threshold awal, dipakai sampai dashboard mengirim nilai dari database
// (sama dengan nilai bawaan dashboard: 18-24 °C dan 70-85 %)
#define TH_DEFAULT_TMIN   18.0f
#define TH_DEFAULT_TMAX   24.0f
#define TH_DEFAULT_HMIN   70.0f
#define TH_DEFAULT_HMAX   85.0f
