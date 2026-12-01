# Panduan Node-RED pada Proyek Andaliman

Panduan ini menjelaskan fungsi Node-RED dan flow yang menghubungkan telemetri
ESP32 ke InfluxDB. Node-RED berjalan bersama Mosquitto melalui Docker Compose.
Untuk persiapan broker dan layanan Docker, lihat
[`panduan-docker.md`](./panduan-docker.md). Untuk panduan semua komponen, lihat
[`alur-terintegrasi.md`](./alur-terintegrasi.md).

## 1. Peran Node-RED

Node-RED menjadi jalur pengolahan dan penyimpanan telemetri:

```text
ESP32 -> MQTT/Mosquitto -> Node-RED -> InfluxDB
```

Node-RED berlangganan ke topik data, status aktuator, dan Wi-Fi. Flow mengubah
payload JSON menjadi InfluxDB Line Protocol, lalu mengirimkannya ke endpoint
HTTP InfluxDB 2.x.

Node-RED **bukan** broker MQTT, bukan pengendali relay, dan bukan API dashboard.
Mosquitto meneruskan pesan MQTT; ESP32 menjalankan logika kontrol; dashboard
membaca data InfluxDB dan mengirim perintah MQTT melalui API Next.js.

## 2. Flow yang berjalan

Flow utama bernama **Andaliman Storage**. Node MQTT menggunakan broker Docker
`mosquitto:1883`. Topik input memakai wildcard `+`, sehingga flow dapat menerima
ID perangkat berbeda.

| Node input | Topik MQTT | Pemeriksaan dan hasil |
|---|---|---|
| **Data sensor** | `andaliman/+/data` | Memvalidasi ID perangkat, suhu, dan kelembapan; menulis measurement `environment`. |
| **Status aktuator** | `andaliman/+/state` | Memvalidasi ID dan mode; menormalkan status relay ke integer 0/1; menulis `actuator_state`. |
| **Status Wi-Fi** | `andaliman/+/wifi` | Membersihkan teks dan status hasil; menulis `wifi_state`. |
| **Hasil scan Wi-Fi** | `andaliman/+/wifi/scan` | Memvalidasi daftar jaringan dan membatasi isinya; menulis `wifi_scan`. |

Setelah konversi, keempat jalur memakai node **Siapkan tulis InfluxDB** dan
**Tulis ke InfluxDB**:

1. Flow membaca URL, organization, bucket, dan token dari environment Node-RED.
2. Flow membuat permintaan `POST` ke `/api/v2/write` dengan presisi milidetik
   dan token pada header autentikasi.
3. Respons InfluxDB `204` berarti penulisan berhasil. Respons dengan status
   selain `204` masuk ke node Debug **Gagal menulis ke InfluxDB**.

Data sensor dan status aktuator diberi timestamp milidetik oleh flow supaya
pesan yang masuk pada detik yang sama tetap dapat menjadi titik terpisah. Data
Wi-Fi ditulis dengan waktu penerimaan InfluxDB.

Measurement dan field yang disimpan:

| Measurement | Field utama | Kegunaan |
|---|---|---|
| `environment` | `suhu`, `kelembapan` | Nilai sensor untuk monitoring dan grafik. |
| `actuator_state` | `kompresor`, `buzzer`, `fan`, `mist`, `mode`, `safe_reason` | Status aktuator dan mode yang dilaporkan firmware. |
| `wifi_state` | `connected`, `rssi`, `ssid`, `ip`, `hasil`, `target`, `id` | Status Wi-Fi dan hasil permintaan ganti jaringan. |
| `wifi_scan` | `networks`, `id` | Daftar jaringan hasil scan, disimpan sebagai teks JSON, beserta ID permintaan. |

Skema lengkap tersedia di
[`topik-mqtt-dan-wiring.md`](./topik-mqtt-dan-wiring.md).

## 3. Menyiapkan dan menjalankan

1. Pastikan Docker Desktop dan InfluxDB berjalan.
2. Jika belum disiapkan, salin `nodered/.env.example` menjadi `nodered/.env`.
   Isi `INFLUX_ORG`, `INFLUX_BUCKET`, dan `INFLUX_TOKEN` dengan nilai yang
   sesuai dengan InfluxDB dan dashboard. Jangan mengisi `INFLUX_URL` di file
   tersebut: Compose menyediakan URL internal
   `http://host.docker.internal:8086`.
3. Buat akun Mosquitto dan siapkan Node-RED sesuai langkah pertama di
   [`panduan-docker.md`](./panduan-docker.md).
4. Dari folder utama repositori, jalankan:

   ```powershell
   docker compose up -d
   ```

5. Buka <http://localhost:1880>. Pada konfigurasi node broker **Broker
   Mosquitto**, gunakan hostname `mosquitto`, port `1883`, dan username/password
   broker yang telah dibuat. Klik **Update**, lalu **Deploy**.
6. Pastikan node broker tersambung dan flow aktif. Lihat tab Debug untuk
   kesalahan konversi atau penulisan InfluxDB.

Kredensial node broker diisi di editor Node-RED dan tidak disimpan dalam
`nodered/flows.json`. Setelah flow diimpor ulang, masukkan kembali kredensial
tersebut.

## 4. Memahami flow dan perubahan flow

Saat pertama kali container berjalan, Compose menyalin `nodered/flows.json` ke
direktori data Node-RED. Sesudahnya, flow aktif dan perubahan dari editor
disimpan di volume Docker `nodered_data`. Karena itu, mengedit file sumber
`nodered/flows.json` saja tidak otomatis mengganti flow yang sudah aktif.

Untuk memasukkan versi flow yang diperbarui:

1. Buka editor Node-RED, pilih **Import**, lalu pilih `nodered/flows.json`.
2. Jika diminta, pilih **replace** untuk mengganti flow yang sudah ada.
3. Buka konfigurasi **Broker Mosquitto**, isi ulang kredensial, lalu **Deploy**.
4. Periksa tab Debug dan pastikan node MQTT tersambung.

Jangan menghapus volume `nodered_data` hanya untuk memperbarui flow; volume itu
juga menyimpan flow aktif dan pengaturan Node-RED.

## 5. Memeriksa dan mencari masalah

Periksa status container dan log dari PowerShell di folder utama:

```powershell
docker compose ps nodered
docker compose logs --tail 50 nodered
```

| Gejala | Pemeriksaan |
|---|---|
| Node MQTT tidak tersambung | Pastikan broker Mosquitto berjalan, hostname node `mosquitto`, port `1883`, serta kredensial benar. |
| Tidak ada pesan di flow | Pastikan ESP32 online dan topik publish sesuai pola `andaliman/<device_id>/...`. Periksa status Wi-Fi dan MQTT perangkat. |
| Pesan masuk tetapi tidak tersimpan | Buka Debug sidebar dan periksa node **Gagal menulis ke InfluxDB**. Pastikan URL internal, nama organization/bucket, token, dan izin tulis token benar. |
| Node-RED tidak melihat perubahan pada `flows.json` | Impor flow dari editor dan Deploy; file sumber hanya disalin otomatis saat inisialisasi pertama. |
| Dashboard belum menampilkan data | Pastikan measurement, `device_id`, dan bucket yang dipakai flow sama dengan yang dibaca dashboard. Dashboard mengharapkan ID perangkat yang dikonfigurasi untuknya. |

Data yang sudah dikirim ke Mosquitto sebelum Node-RED tersambung tidak otomatis
menjadi riwayat; telemetri sensor yang tidak retained harus diterbitkan ulang
oleh perangkat. Pesan threshold retained adalah pesan perintah ke ESP32, bukan
data riwayat untuk Node-RED.

## 6. Batas dan keamanan

- Node-RED UI hanya dipetakan ke `127.0.0.1:1880` pada konfigurasi Compose
  proyek ini. Jangan membuka editor Node-RED ke jaringan publik tanpa
  autentikasi dan perlindungan jaringan yang sesuai.
- Jangan memasukkan token InfluxDB atau password broker ke file flow, repositori,
  tangkapan layar, atau log yang dibagikan.
- Mosquitto saat ini memakai port 1883 tanpa TLS. Jangan meneruskan port tersebut
  langsung ke internet; lihat bagian keamanan di
  [`panduan-mosquitto.md`](./panduan-mosquitto.md).
