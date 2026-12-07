# Alur Sistem Andaliman yang Terintegrasi

Dokumen ini merangkum cara kerja seluruh komponen saat berjalan bersama:
firmware ESP32, broker Mosquitto, Node-RED, InfluxDB, dashboard Next.js, dan
Supabase. Panduan per komponen:
[`panduan-mosquitto.md`](./panduan-mosquitto.md),
[`panduan-nodered.md`](./panduan-nodered.md), dan
[`panduan-dashboard.md`](./panduan-dashboard.md).

## 1. Peta komponen

```text
              TELEMETRI
DHT22 -> ESP32 -- data/state/wifi --> Mosquitto --> Node-RED --> InfluxDB
                                                  \-> Telegram (peringatan)
          ^                                                   |       |
          |                                                   |       +--> riwayat dan status
          |                                                   |             dibaca dashboard
          |                                                   v
          +-- cmd/mode, cmd/actuator, cmd/threshold, cmd/wifi -- API Next.js
                                                               |
Browser <---------------- halaman dashboard ------------------+
   |                                                           |
   +---------------- login dan sesi ------------------------> Supabase
                                                               |
                                      konfigurasi, role, alarm, log, device
```

Ringkasnya:

- **ESP32** membaca DHT22, menjalankan kontrol lokal, mengendalikan relay, dan
  menerbitkan laporan MQTT.
- **Mosquitto** merutekan pesan berdasarkan topik dan autentikasi klien.
- **Node-RED** menerima telemetri MQTT, menuliskannya ke InfluxDB, dan
  meneruskan peringatan perubahan sensor/relay ke Telegram.
- **InfluxDB** menyimpan time series yang dibaca dashboard.
- **Dashboard Next.js** menyediakan halaman untuk pengguna dan API server untuk
  query data, mengirim perintah MQTT, dan mengelola data Supabase.
- **Supabase** menyediakan autentikasi serta penyimpanan profil/role dan data
  aplikasi seperti thresholds, alarm, control logs, serta daftar perangkat.

Mosquitto tidak menyimpan riwayat grafik dan Node-RED tidak mengendalikan
aktuator. Kontrol otomatis tetap berjalan pada firmware, bukan pada browser.

## 2. Alur telemetri: ESP32 ke dashboard

1. Firmware membaca suhu dan kelembapan. Kontrol AUTO/SAFE tetap diproses oleh
   ESP32 secara lokal.
2. ESP32 menerbitkan pembacaan pada
   `andaliman/<DEVICE_ID>/data` kira-kira setiap 5 detik. Status aktuator dan
   mode diterbitkan pada `.../state` saat berubah dan secara berkala.
3. Mosquitto menerima pesan dan meneruskannya ke subscriber Node-RED yang cocok
   dengan pola topik `andaliman/+/...`.
4. Node-RED memvalidasi payload, mengubahnya menjadi Line Protocol, lalu
   mengirim permintaan tulis ke InfluxDB. Flow juga membandingkan data dengan
   threshold retained dan meneruskan peringatan perubahan sensor/relay ke
   Telegram.
5. InfluxDB menyimpan measurement `environment` dan `actuator_state` beserta
   tag `device_id`. Node-RED juga menulis `wifi_state` dan `wifi_scan`.
6. API Next.js melakukan query InfluxDB untuk nilai terbaru dan histori.
   Halaman browser memanggil API tersebut secara berkala dan memperbarui
   tampilan.

Dashboard menyatakan perangkat online jika ada laporan lingkungan atau status
aktuator yang masih baru. Batas yang dipakai API adalah 30 detik; status relay
yang lebih lama tidak diperlakukan sebagai status terkini. Halaman historis
menampilkan data yang benar-benar sudah tersimpan, bukan data yang dihitung
ulang oleh dashboard.

## 3. Alur kontrol: dashboard ke ESP32

1. Pengguna login. API dashboard memeriksa sesi Supabase dan role dari profil.
2. Untuk aksi admin, API memvalidasi isi perintah dan hak admin, lalu memastikan
   status kontrol ESP32 yang tersimpan di InfluxDB masih baru (maksimal 30
   detik). Perintah ON/OFF hanya diterima jika mode terakhir yang dilaporkan
   adalah MANUAL.
3. API dashboard menerbitkan JSON ke Mosquitto melalui koneksi MQTT server
   dashboard. Respons sukses berarti broker menerima pesan, bukan konfirmasi
   bahwa aktuator fisik sudah bekerja.
4. Mosquitto meneruskan pesan ke ESP32 yang berlangganan pada topik perintah.
5. Firmware memvalidasi nilai perintah, menerapkan mode/aksi sesuai aturan
   kontrol, lalu menerbitkan laporan status aktuator.
6. Node-RED menyimpan laporan status itu di InfluxDB; dashboard membacanya pada
   polling berikutnya.

Perintah mode dan aktuator tidak retained. Jika status perangkat offline atau
belum ada laporan state baru, API menolak perintah; jika koneksi terputus tepat
setelah pemeriksaan, broker tetap tidak menyimpan perintah untuk dikirim
kemudian. Tunggu laporan `state` terbaru untuk memastikan mode/output sudah
berubah. Status relay hanya menunjukkan keluaran firmware, bukan umpan balik
bahwa beban fisik benar-benar aktif.

### Mengubah threshold

Threshold memiliki alur tambahan:

1. Admin mengisi batas suhu dan kelembapan. Dashboard menolak batas bawah yang
   sama dengan atau lebih besar dari batas atas.
2. API menyimpan nilai ke tabel `thresholds` di Supabase.
3. API menerbitkan nilai terbaru ke `cmd/threshold` sebagai pesan retained.
4. ESP32 menerima threshold saat online atau saat tersambung kembali, lalu
   menerapkannya tanpa upload ulang firmware.

Penyimpanan Supabase dan pengiriman MQTT merupakan dua langkah. Jika broker
tidak tersedia, API dapat melaporkan bahwa nilai sudah disimpan tetapi belum
berhasil disinkronkan; periksa status sinkronisasi sebelum menganggap ESP32
sudah menerima nilai.

### Mengubah Wi-Fi

1. Admin meminta scan atau mengirim pilihan jaringan dari panel Wi-Fi.
2. API menerbitkan `cmd/wifi` dengan ID permintaan. Untuk aksi connect, payload
   juga berisi password jaringan tujuan.
3. Firmware mencoba koneksi baru dan memastikan broker dapat dijangkau sebelum
   memakai jaringan baru. Jika gagal, perangkat mencoba kembali jaringan lama.
4. ESP32 menerbitkan status/hasil pada `wifi` dan daftar hasil pemindaian pada
   `wifi/scan`. Node-RED menyimpan hasilnya di InfluxDB.
5. Dashboard membaca status hasil terbaru dan mencocokkan ID agar hasil yang
   ditampilkan merujuk ke permintaan admin tersebut.

Pesan scan/hasil dan perintah Wi-Fi tidak retained. Password jaringan pada
payload MQTT tidak terenkripsi pada konfigurasi port 1883 saat ini. Saat ESP32
offline, gunakan portal setup Wi-Fi lokal firmware.

## 4. Alur autentikasi dan data aplikasi

- Login dan identitas pengguna dikelola Supabase Auth; role dibaca dari profil
  Supabase.
- API memerlukan sesi login. Endpoint kontrol, threshold, Wi-Fi, dan pengelolaan
  data tertentu hanya mengizinkan admin.
- Dashboard mengambil data time series dari InfluxDB; daftar perangkat,
  thresholds, alarm, dan log perintah berasal dari Supabase.
- Alarm yang terlihat pada tabel dashboard adalah catatan pada Supabase.
  Logika buzzer dan kondisi SAFE dijalankan firmware secara terpisah; status
  alarm pada halaman tidak menggantikan pemeriksaan kondisi perangkat.

## 5. Urutan menyalakan sistem

Ikuti urutan ini untuk menguji instalasi yang sudah memiliki konfigurasi:

1. **Siapkan data dan kredensial.** Pastikan InfluxDB serta proyek Supabase
   dapat dijangkau. Periksa nama organization/bucket/token, akun Mosquitto, dan
   ID perangkat; jangan menaruh rahasia di Git.
2. **Jalankan layanan Docker.** Dari folder utama:

   ```powershell
   docker compose up -d
   docker compose ps
   ```

   Mosquitto dan Node-RED harus berjalan. Pastikan Node-RED menggunakan
   `mosquitto:1883`, kredensial broker benar, environment InfluxDB terisi, dan
   flow sudah **Deploy**.
3. **Siapkan firmware.** Pastikan SSID/password Wi-Fi, `MQTT_HOST` (IP komputer
   broker yang dapat dijangkau ESP32), kredensial MQTT, dan `DEVICE_ID` sesuai.
   Nyalakan ESP32.
4. **Jalankan dashboard.** Isi `dashboard-andaliman/.env.local` dengan
   konfigurasi Supabase, InfluxDB, dan MQTT yang sesuai. Dari folder dashboard:

   ```powershell
   npm run dev
   ```

   Buka <http://localhost:3000> dan login.
5. **Konfirmasi aliran data.** Pastikan dashboard menunjukkan bacaan dan waktu
   pembaruan baru, bukan hanya koneksi MQTT dashboard. Periksa status ESP32,
   flow Debug Node-RED, serta data di InfluxDB bila ada bagian yang belum
   muncul.

Panduan setup password broker, Node-RED, dan Compose lebih rinci ada di
[`panduan-docker.md`](./panduan-docker.md).

## 6. Checklist pengujian ujung-ke-ujung

| Pengujian | Hasil yang diharapkan |
|---|---|
| ESP32 online dan mengirim sensor | Pesan `data` terlihat oleh flow Node-RED dan bacaan terbaru muncul di dashboard. |
| Perubahan kondisi sensor/status relay | Flow menulis measurement; dashboard memperbarui nilai dan status dalam polling berikutnya. |
| Admin memilih mode | API menerima permintaan, pesan `cmd/mode` dikirim, firmware mengubah mode, dan laporan `state` terbaru terlihat. |
| Admin mengganti threshold | Nilai berubah di Supabase dan dashboard; ESP32 menerima nilai melalui pesan retained `cmd/threshold`. |
| Admin meminta scan Wi-Fi saat ESP32 online | ESP32 mengirim daftar jaringan; Node-RED menyimpan scan; dashboard menampilkan hasil untuk ID permintaan yang sama. |
| Mosquitto atau ESP32 dimatikan | Dashboard akhirnya menandai perangkat offline setelah tidak menerima laporan baru. Kontrol lokal ESP32 berhenti hanya jika perangkat itu sendiri dimatikan, bukan karena dashboard tertutup. |

Saat uji aktuator, pastikan area aman dan perhatikan batas beban listrik. Status
ON di dashboard adalah laporan output firmware, bukan konfirmasi bahwa beban
fisik benar-benar aktif.

Notifikasi Telegram memerlukan `TELEGRAM_BOT_TOKEN` dan `TELEGRAM_CHAT_ID` di
`nodered/.env`. Flow melaporkan perubahan pembacaan sensor, SAFE akibat sensor
gagal, dan perubahan status output relay. Kerusakan fisik aktuator hanya bisa
dipastikan dengan sensor umpan balik tambahan; status relay saja tidak cukup.

## 7. Pemeriksaan masalah berdasarkan jalur

| Bagian yang gagal | Urutan pemeriksaan |
|---|---|
| ESP32 tidak tersambung ke broker | Periksa daya/Wi-Fi, `MQTT_HOST`, IP LAN komputer, firewall port 1883, serta username/password ESP32. |
| Broker tersambung tetapi Node-RED tidak menerima data | Periksa node MQTT broker, status **Deploy**, pola topik, dan log Mosquitto/Node-RED. |
| Node-RED menerima pesan tetapi InfluxDB kosong | Periksa Debug node penulisan, alamat/akses InfluxDB dari container, nama organization/bucket, token dan izin tulis. |
| InfluxDB berisi data tetapi dashboard kosong | Samakan `INFLUX_URL`, organization, bucket, token, dan `DEVICE_ID` di dashboard dengan data yang ditulis flow. Pastikan sesi dashboard aktif. |
| Dashboard terhubung ke MQTT tetapi perangkat offline | Koneksi dashboard ke broker dan koneksi ESP32 adalah dua status berbeda. Periksa ESP32 serta usia data/status di InfluxDB. |
| Perintah dashboard gagal | Pastikan role admin, broker dashboard tersambung, ESP32 online, dan jenis/nilai perintah valid. Perintah mode/aktuator tidak tersimpan untuk perangkat offline. |
| Status Wi-Fi tidak berubah | Pastikan ESP32 tersambung saat perintah dikirim, flow menerima `wifi`/`wifi/scan`, InfluxDB menyimpan `wifi_state`/`wifi_scan`, dan hasil memakai ID permintaan yang sedang ditunggu. |

Untuk detail log per layanan, lihat
[`panduan-mosquitto.md`](./panduan-mosquitto.md),
[`panduan-nodered.md`](./panduan-nodered.md), dan
[`panduan-dashboard.md`](./panduan-dashboard.md).

## 8. Batas keamanan integrasi

- Port MQTT 1883 tidak terenkripsi. Jangan mengekspos broker langsung ke
  internet; gunakan jaringan privat/VPN atau TLS dengan sertifikat broker yang
  diverifikasi.
- Payload `cmd/wifi` berisi password Wi-Fi dan tidak boleh retained.
- Rahasiakan file `.env.local`, `nodered/.env`, file password Mosquitto, token
  InfluxDB, serta kredensial yang sudah dimasukkan ke firmware.
- Token bot Telegram adalah rahasia; simpan di `nodered/.env` dan jangan commit
  atau bagikan.
- Jangan menerbitkan perintah aktuator uji pada perangkat yang terhubung tanpa
  memastikan lingkungan aman; pesan tersebut dapat mengaktifkan relay.
