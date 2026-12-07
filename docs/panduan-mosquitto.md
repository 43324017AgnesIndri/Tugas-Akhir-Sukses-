# Panduan Mosquitto pada Proyek Andaliman

Dokumen ini menjelaskan fungsi Mosquitto, aliran pesan MQTT, cara menjalankan
dan memeriksa broker, serta hal yang perlu diketahui saat menggunakan dashboard
dan ESP32. Panduan Docker lengkap untuk menyiapkan broker dan Node-RED ada di
[`panduan-docker.md`](./panduan-docker.md); daftar topik lengkap dan wiring ada
di [`topik-mqtt-dan-wiring.md`](./topik-mqtt-dan-wiring.md). Panduan Node-RED,
dashboard, dan alur sistem menyeluruh tersedia di
[`panduan-nodered.md`](./panduan-nodered.md),
[`panduan-dashboard.md`](./panduan-dashboard.md), dan
[`alur-terintegrasi.md`](./alur-terintegrasi.md).

## 1. Apa peran Mosquitto?

Mosquitto adalah broker MQTT: perantara pesan antara perangkat dan aplikasi.
Klien yang mengirim pesan disebut **publisher**, sedangkan klien yang menerima
pesan disebut **subscriber**. Pesan dikirim ke sebuah **topik**. Broker
meneruskan pesan tersebut ke klien yang subscribe ke topik yang cocok.

Dalam proyek ini, Mosquitto:

- menerima data sensor dan status dari ESP32;
- meneruskan data itu ke Node-RED untuk disimpan ke InfluxDB;
- menerima perintah dari API dashboard dan meneruskannya ke ESP32;
- menyimpan pesan tertentu yang ditandai *retained*, sehingga klien yang baru
  tersambung dapat langsung menerima nilai terakhirnya.

Mosquitto tidak membaca atau mengartikan JSON, mengendalikan relay, menghitung
threshold, maupun menyimpan riwayat grafik. Firmware ESP32 yang menjalankan
logika kontrol; Node-RED yang meneruskan telemetri ke InfluxDB; dashboard
membaca riwayat dari InfluxDB dan menerbitkan perintah melalui broker.

## 2. Alur pesan pada proyek

```text
SHT40 -> ESP32 --data/state--> Mosquitto --> Node-RED --> InfluxDB --> Dashboard
                                  ^                                |
                                  +-------- perintah MQTT <--------+
```

Lebih rinci:

1. ESP32 membaca sensor dan menjalankan kontrol lokal, termasuk saat jaringan
   sedang terputus.
2. ESP32 mengirim telemetri ke Mosquitto. Koneksi MQTT terputus tidak
   menghentikan logika kontrol lokal.
3. Node-RED berlangganan ke topik perangkat, lalu menulis data sensor, aktuator,
   dan Wi-Fi ke InfluxDB.
4. Dashboard membaca riwayat dari InfluxDB. API server dashboard menerbitkan
   perintah ke topik `cmd/...`; ESP32 yang berlangganan menerima dan
   memvalidasi perintah itu.
5. Setelah menjalankan perintah, ESP32 mengirim status aktuator kembali.
   Dashboard menampilkan laporan ESP32, bukan bukti arus listrik atau kondisi
   fisik beban.

Node-RED terhubung ke broker menggunakan nama layanan Docker `mosquitto`.
Dashboard dan ESP32 berjalan di luar jaringan internal Compose, sehingga
dashboard menggunakan `MQTT_URL` dan ESP32 menggunakan `MQTT_HOST` yang bisa
dijangkau dari perangkat. Untuk ESP32, gunakan IP LAN komputer yang menjalankan
broker—bukan `localhost` atau `0.0.0.0`.

## 3. Konfigurasi broker yang dipakai

Compose menjalankan image `eclipse-mosquitto:2`, membuka port `1883`, dan
memasang konfigurasi [`mosquitto.conf`](../mosquitto/config/mosquitto.conf).
Konfigurasi saat ini:

| Pengaturan | Fungsi |
|---|---|
| `listener 1883` | Mendengarkan koneksi MQTT pada port 1883. |
| `allow_anonymous false` | Menolak klien tanpa autentikasi. |
| `password_file /mosquitto/data/passwd` | Menggunakan file password di direktori data container. |
| `persistence true` | Mengaktifkan penyimpanan state broker, termasuk pesan retained. |

Compose memasang `mosquitto/runtime` sebagai `/mosquitto/data`. Dengan demikian,
file password yang dipakai saat dijalankan adalah
`mosquitto/runtime/passwd`; file di `mosquitto/config` bukan file yang dirujuk
oleh konfigurasi Compose saat ini. Data broker tersimpan di direktori runtime
tersebut.

Gunakan akun terpisah untuk klien:

- `dashboard`: kredensial di `dashboard-andaliman/.env.local`
  (`MQTT_USERNAME` dan `MQTT_PASSWORD`);
- `esp32`: kredensial di `firmware-esp32/config.h`
  (`MQTT_USER` dan `MQTT_PASSWORD`);
- Node-RED: kredensial broker di konfigurasi node broker Mosquitto, lalu
  **Deploy** flow.

Nama pengguna dan password di masing-masing tempat harus cocok dengan akun
yang dibuat di file password broker. Jangan memasukkan password asli ke
dokumentasi, flow yang disimpan ke Git, tangkapan layar, atau log yang dibagikan.

## 4. Topik dan perilaku pesan

ID perangkat saat ini `andaliman01`; pola topiknya
`andaliman/<DEVICE_ID>/<jenis>`. Tabel berikut merangkum pesan yang dipakai
aplikasi.

| Topik | Arah | Isi/frekuensi | Retained |
|---|---|---|---|
| `andaliman/andaliman01/data` | ESP32 → broker → Node-RED | Suhu dan kelembapan, setiap 5 detik | Tidak |
| `andaliman/andaliman01/state` | ESP32 → broker → Node-RED | Status relay dan mode saat berubah serta setiap 10 detik | Tidak |
| `andaliman/andaliman01/status` | ESP32 ↔ broker | `online`; broker menerbitkan `offline` jika koneksi putus mendadak | Ya |
| `andaliman/andaliman01/cmd/mode` | Dashboard → ESP32 | Mode `AUTO`, `MANUAL`, atau `SAFE` | Tidak |
| `andaliman/andaliman01/cmd/actuator` | Dashboard → ESP32 | Target aktuator dan nilai ON/OFF | Tidak |
| `andaliman/andaliman01/cmd/threshold` | Dashboard → ESP32 | Batas suhu dan kelembapan | Ya |
| `andaliman/andaliman01/cmd/wifi` | Dashboard → ESP32 | Perintah scan atau sambung Wi-Fi | Tidak |
| `andaliman/andaliman01/wifi` | ESP32 → broker → Node-RED | Status koneksi dan hasil ganti Wi-Fi | Tidak |
| `andaliman/andaliman01/wifi/scan` | ESP32 → broker → Node-RED | Hasil pemindaian jaringan | Tidak |

**Retained** berarti broker menyimpan pesan terakhir untuk topik tersebut dan
mengirimkannya kepada subscriber baru. Threshold retained agar ESP32 yang baru
tersambung mendapat batas terakhir tanpa menunggu perubahan dari dashboard.
Status retained agar dashboard dapat melihat status terakhir; Last Will
memperbaruinya menjadi `offline` saat koneksi ESP32 terputus tanpa sempat
berpamitan.

Perintah mode dan aktuator sengaja bukan retained. Setelah ESP32 restart,
perintah lama—terutama perintah menyalakan aktuator—tidak dikirim ulang; mode
awal kembali ke `AUTO`. Perintah Wi-Fi juga bukan retained karena payload
`connect` dapat memuat password Wi-Fi. Jangan mengubahnya menjadi retained.

Untuk format JSON setiap pesan dan rincian keselamatan kontrol, lihat
[`topik-mqtt-dan-wiring.md`](./topik-mqtt-dan-wiring.md).

## 5. Menjalankan dan menghentikan

Jalankan perintah dari direktori utama repositori di PowerShell:

```powershell
docker compose up -d
docker compose ps
```

Perintah pertama menyalakan Mosquitto dan Node-RED. InfluxDB harus sudah
tersedia untuk penyimpanan data Node-RED. Jika ini pemasangan pertama, siapkan
akun broker, file environment Node-RED, dan kredensial node broker mengikuti
bagian **Persiapan pertama kali** di [`panduan-docker.md`](./panduan-docker.md).

Untuk melihat log:

```powershell
docker compose logs --tail 50 mosquitto
docker compose logs -f mosquitto
```

Untuk menghentikan layanan:

```powershell
docker compose down
```

Perintah ini menghentikan container, tetapi tidak menghapus direktori runtime
Mosquitto atau volume data Node-RED.

## 6. Memeriksa koneksi dan pesan

1. Pastikan container Mosquitto berjalan:

   ```powershell
   docker compose ps mosquitto
   docker compose logs --tail 50 mosquitto
   ```

2. Pastikan Node-RED sudah **Deploy**, node broker Mosquitto memakai hostname
   `mosquitto`, port `1883`, dan kredensial yang benar. Buka Node-RED di
   <http://localhost:1880>.
3. Pastikan dashboard memakai `MQTT_URL` yang menunjuk ke broker dan username
   serta password yang cocok di `.env.local`. Endpoint status MQTT dashboard
   memerlukan login.
4. Pastikan `MQTT_HOST` di firmware menunjuk ke IP LAN komputer broker dan
   `MQTT_USER`/`MQTT_PASSWORD` cocok dengan akun `esp32`.
5. Saat ESP32 tersambung, periksa log broker dan dashboard. Status perangkat
   serta data sensor kemudian diteruskan Node-RED ke InfluxDB.

Port `1883` adalah protokol MQTT, bukan HTTP. Membukanya di browser bukan cara
memeriksa broker dan biasanya menghasilkan galat protokol. Gunakan log Docker,
indikator koneksi dashboard, atau klien MQTT. Jika memakai `mosquitto_sub`
untuk melihat telemetri, berlangganan hanya ke topik baca seperti
`andaliman/andaliman01/data` atau `andaliman/andaliman01/status`. Hindari
menerbitkan perintah uji ke topik `cmd/actuator` pada perangkat yang terhubung:
perintah tersebut dapat mengaktifkan relay.

## 7. Troubleshooting

| Gejala | Yang perlu diperiksa |
|---|---|
| Container Mosquitto berhenti atau restart terus | Baca `docker compose logs --tail 50 mosquitto`. Pastikan konfigurasi tersedia, file password ada di `mosquitto/runtime/passwd`, dan broker dapat membaca file tersebut. |
| Log menunjukkan autentikasi ditolak | Pastikan username dan password klien sama dengan akun broker. Periksa dashboard `.env.local`, firmware `config.h`, dan pengaturan node broker Node-RED. Setelah mengubah file environment dashboard, jalankan ulang proses Next.js. |
| Dashboard menyatakan broker tidak terjangkau | Pastikan Compose berjalan dan `MQTT_URL` memakai alamat/port yang dapat dijangkau proses dashboard. Untuk dashboard di komputer yang sama, URL lokal biasanya `mqtt://localhost:1883`. |
| ESP32 offline tetapi dashboard tersambung | Periksa `MQTT_HOST`, IP LAN komputer broker, koneksi Wi-Fi ESP32, firewall port 1883, serta apakah ESP32 dan komputer berada di jaringan yang saling menjangkau. |
| Node-RED tersambung tetapi tidak ada data di InfluxDB | Pastikan node broker mengarah ke `mosquitto:1883`, flow sudah di-Deploy, dan konfigurasi InfluxDB di `nodered/.env` benar. |
| Dashboard tidak segera menerima perintah | ESP32 harus tersambung ke broker dan subscribe ke topik perintah. Perintah mode/aktuator yang diterbitkan ketika perangkat offline tidak disimpan untuk dikirim kemudian. |
| `localhost:1883` gagal dari ESP32 | `localhost` menunjuk ke ESP32 itu sendiri. Ganti `MQTT_HOST` dengan IP LAN komputer yang menjalankan broker. |

Jangan menghapus file runtime atau volume sebagai langkah troubleshooting
pertama. Penghapusan dapat menghilangkan konfigurasi password atau state/data
yang masih diperlukan.

## 8. Batas keamanan yang penting

- Autentikasi wajib diaktifkan, tetapi port 1883 saat ini tidak memakai TLS.
  MQTT pada port ini tidak mengenkripsi isi pesan atau kredensial di jaringan.
- Jangan mengekspos port 1883 langsung ke internet. Gunakan jaringan privat/VPN
  atau konfigurasi TLS broker pada port 8883, sertifikat yang tervalidasi, dan
  aturan firewall yang membatasi sumber koneksi.
- Firmware hanya memverifikasi sertifikat broker bila TLS diaktifkan dan
  sertifikat CA dikonfigurasi. Jangan memakai mode TLS tanpa verifikasi
  sertifikat untuk penggunaan sungguhan.
- Payload `cmd/wifi` berisi password jaringan tujuan. Walaupun tidak retained,
  payload tetap dapat diamati oleh klien yang berwenang pada topik tersebut;
  kredensial broker bukan pengganti enkripsi transport.
- Batasi kredensial broker dan akses jaringan hanya kepada perangkat/layanan
  yang memerlukannya. Jangan membagikan file password, `.env.local`, atau
  `config.h` yang sudah diisi kredensial.
