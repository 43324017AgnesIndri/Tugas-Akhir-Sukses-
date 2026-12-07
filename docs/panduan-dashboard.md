# Panduan Dashboard Andaliman

Panduan ini menjelaskan fungsi dan cara menggunakan dashboard web, sumber
datanya, hak akses, serta pengaturan yang diperlukan. Untuk memahami bagaimana
dashboard terhubung dengan ESP32, Mosquitto, Node-RED, InfluxDB, dan Supabase,
lihat [`alur-terintegrasi.md`](./alur-terintegrasi.md).

## 1. Fungsi dashboard

Dashboard adalah aplikasi Next.js yang menyediakan halaman monitoring,
kontrol, riwayat, pengelolaan threshold, perangkat, pengguna, dan Wi-Fi ESP32.
Dashboard berkomunikasi dengan layanan lain melalui server/API:

- **InfluxDB** untuk telemetri sensor, status aktuator, dan status Wi-Fi;
- **Supabase** untuk login, profil/role, data konfigurasi, alarm, dan log
  perintah;
- **Mosquitto** untuk mengirim perintah dari API dashboard ke ESP32 melalui
  MQTT.

Browser tidak berkomunikasi langsung dengan Mosquitto atau memakai token
InfluxDB. API dashboard memeriksa sesi pengguna dan, untuk aksi administratif,
memeriksa role lagi di server.

## 2. Menjalankan dashboard secara lokal

### Konfigurasi

Buat `dashboard-andaliman/.env.local` secara lokal dan isi variabel yang
diperlukan:

| Variabel | Fungsi |
|---|---|
| `NEXT_PUBLIC_SUPABASE_URL` | URL proyek Supabase untuk login dan database. |
| `NEXT_PUBLIC_SUPABASE_ANON_KEY` | Kunci publik Supabase yang digunakan aplikasi/browser. |
| `SUPABASE_SERVICE_ROLE_KEY` | Kunci server untuk operasi administratif; rahasiakan dan jangan beri awalan `NEXT_PUBLIC_`. |
| `INFLUX_URL` | URL InfluxDB yang dapat dijangkau proses dashboard. |
| `INFLUX_ORG` | Organization InfluxDB. |
| `INFLUX_BUCKET` | Bucket yang berisi measurement proyek. |
| `INFLUX_TOKEN` | Token InfluxDB untuk query dari server dashboard. |
| `MQTT_URL` | Alamat broker yang dapat dijangkau proses dashboard, misalnya `mqtt://localhost:1883` untuk proses lokal di komputer yang sama. |
| `MQTT_USERNAME`, `MQTT_PASSWORD` | Kredensial akun Mosquitto untuk dashboard. |
| `DEVICE_ID` | ID perangkat yang dibaca dashboard; bawaan `andaliman01`. Samakan dengan ID yang dikirim ESP32. |

Jangan menyalin nilai rahasia ke dokumentasi atau Git. `SUPABASE_SERVICE_ROLE_KEY`
dan `INFLUX_TOKEN` hanya digunakan oleh server; keduanya tidak boleh dijadikan
variabel `NEXT_PUBLIC_*`.

Pastikan Supabase, InfluxDB, Mosquitto, dan Node-RED sudah disiapkan. Dari
PowerShell:

```powershell
cd dashboard-andaliman
npm install
npm run dev
```

Buka <http://localhost:3000>. Setelah mengubah `.env.local`, hentikan lalu
jalankan ulang proses Next.js agar nilai baru dibaca. Cara menjalankan layanan
pendukung ada di [`panduan-docker.md`](./panduan-docker.md).

## 3. Role dan hak akses

Setiap API dashboard memerlukan sesi login. Role disimpan pada profil Supabase
dan diperiksa lagi oleh API.

| Role | Hak akses utama |
|---|---|
| **Viewer** | Melihat monitoring, riwayat, alarm, daftar perangkat, threshold, status MQTT dan status Wi-Fi. Tidak dapat mengubah mode/aktuator, threshold, Wi-Fi, menandai alarm telah dibaca, atau mengelola pengguna/perangkat. |
| **Admin** | Semua hak viewer, ditambah mengirim kontrol, mengubah threshold, meminta scan/mengganti Wi-Fi ESP32, menandai alarm telah dibaca, mengelola data perangkat, dan membuat/mengubah/menghapus akun lain. |

Admin tidak dapat mengubah role atau menghapus akun dirinya sendiri melalui
halaman pengguna. Jika sesi kedaluwarsa, dashboard mengarahkan pengguna kembali
ke login.

## 4. Halaman dan cara penggunaan

Menu utama ada di sidebar. Nama menu pada antarmuka saat ini menggunakan
bahasa Inggris.

| Halaman | Kegunaan |
|---|---|
| **Dashboard** (`/`) | Ringkasan suhu, kelembapan, status perangkat, grafik, status aktuator, alarm, dan koneksi broker MQTT. Data terbaru diperbarui berkala. |
| **Monitoring** (`/monitoring`) | Nilai terbaru, batas threshold, grafik, statistik minimum/rata-rata/maksimum, serta status aktuator. Pilih rentang waktu untuk mengubah tampilan. |
| **Control** (`/kontrol`) | Memilih mode `AUTO`, `MANUAL`, atau `SAFE`; menampilkan status relay. Kontrol ON/OFF hanya aktif untuk admin ketika perangkat melaporkan mode `MANUAL` dan status relay terbaru. |
| **Threshold Settings** (`/threshold`) | Melihat batas suhu/kelembapan. Admin mengisi batas valid (`-40 < suhu_min < suhu_max < 85 °C`, `0 <= lembap_min < lembap_max <= 100%`), lalu memilih **Apply Thresholds**. Perubahan disimpan ke Supabase dan dikirim ke ESP32 lewat MQTT retained. Jika broker tidak tersedia, dashboard memberi tahu bahwa nilai tersimpan tetapi belum dikirim ke perangkat. |
| **Data History** (`/riwayat`) | Melihat grafik dan tabel historis suhu/kelembapan dari measurement `environment` dan `environment_manual`, memilih rentang 24 jam/7 hari/30 hari, lalu mengunduh CSV. Tampilan 24 jam menggunakan data mentah; rentang 7/30 hari diringkas per jendela waktu. Pembacaan manual dapat ditambahkan dengan script di `dashboard-andaliman/scripts/`. |
| **Alarms and Logs** (`/alarm`) | Melihat catatan alarm dari Supabase dan log perintah kontrol. Admin dapat menandai alarm sebagai telah dibaca. Log perintah hanya mencatat aksi dashboard; status aktuator aktual tetap berasal dari ESP32. |
| **Devices** (`/perangkat`) | Melihat status dan waktu terakhir perangkat yang terdaftar. Admin dapat menambah perangkat dan mengubah nama/lokasi. ID harus sama dengan tag `device_id` yang dikirim ke InfluxDB. Dashboard saat ini membaca data operasional dari satu `DEVICE_ID` utama. |
| **Users** (`/pengguna`) | Khusus admin: membuat akun, memilih role `viewer`/`admin`, mengubah role, dan menghapus akun selain akun yang sedang dipakai. Password minimal 8 karakter. |

### Mode dan aktuator

- **AUTO**: firmware ESP32 menjalankan logika berdasarkan sensor dan threshold.
- **MANUAL**: admin dapat meminta setiap aktuator ON atau OFF. Kontrol
  dashboard hanya dibuka setelah ESP32 melaporkan mode MANUAL dan status
  aktuator terbaru.
- **SAFE**: firmware mematikan semua aktuator. Firmware juga dapat masuk SAFE
  otomatis jika sensor gagal; dashboard menampilkan alasan bila laporan tersedia.

Kirim perintah hanya ketika perangkat online. Mode dan aktuator tidak retained,
sehingga perintah yang dikirim ketika perangkat offline tidak dijadwalkan untuk
dikirim ulang ketika ESP32 menyambung kembali. Indikator output ON/OFF
menunjukkan laporan firmware, bukan pengukuran listrik beban.

### Wi-Fi ESP32

Tombol Wi-Fi di bagian atas dashboard menunjukkan status ESP32, bukan laptop.
Admin dapat meminta scan ketika ESP32 online, memilih jaringan 2,4 GHz, lalu
memasukkan password jika diperlukan. Hasil scan dan percobaan koneksi
ditampilkan setelah perangkat melapor kembali.

Perintah `connect` membawa password Wi-Fi dalam payload MQTT dan tidak boleh
retained. Pada setup saat ini, MQTT port 1883 tidak terenkripsi. Jika ESP32
offline, gunakan portal setup lokal firmware; dashboard tidak dapat meminta
scan lewat broker saat perangkat tidak tersambung.

## 5. Bagaimana dashboard membaca status

- Halaman utama mengambil status perangkat dan bacaan terbaru dari InfluxDB
  sekitar setiap 5 detik.
- Dashboard menganggap data perangkat terbaru dalam 30 detik sebagai online.
  Status aktuator hanya ditampilkan sebagai valid bila laporan statusnya juga
  baru.
- Riwayat dan grafik berasal dari InfluxDB, bukan dari buffer browser. Data yang
  belum pernah masuk InfluxDB tidak dapat muncul sebagai riwayat.
- Grafik dapat menggunakan rentang 1 jam, 6 jam, 24 jam, 7 hari, atau 30 hari.
  Untuk rentang lebih panjang, API merata-ratakan data per jendela agar
  hasilnya lebih ringan.
- Peringatan koneksi broker pada dashboard menunjukkan koneksi **server
  dashboard ke Mosquitto**. Itu tidak dengan sendirinya membuktikan ESP32 sedang
  online; status ESP32 ditentukan dari data/status perangkat yang tersimpan di
  InfluxDB.

## 6. Jika dashboard tidak menampilkan data

1. Pastikan pengguna sudah login dan role-nya sesuai dengan aksi yang dicoba.
2. Periksa `INFLUX_URL`, `INFLUX_ORG`, `INFLUX_BUCKET`, dan `INFLUX_TOKEN` di
   `.env.local`, lalu restart Next.js jika ada perubahan.
3. Periksa bahwa data sudah ditulis Node-RED ke bucket yang sama dan
   `device_id` cocok dengan `DEVICE_ID`.
4. Untuk status broker, pastikan Mosquitto berjalan dan `MQTT_URL`,
   `MQTT_USERNAME`, serta `MQTT_PASSWORD` dapat digunakan oleh server dashboard.
5. Untuk kontrol, pastikan ESP32 tersambung ke broker dan laporan statusnya
   masih baru. Perintah aktuator hanya dapat dikirim saat mode MANUAL. Respons
   sukses berarti broker menerima perintah; tunggu laporan state terbaru untuk
   memeriksa perubahan mode/output.
6. Untuk pengelolaan user, periksa `SUPABASE_SERVICE_ROLE_KEY` di sisi server.
   Jangan mengirim key tersebut ke browser atau membagikannya.

Baca log proses Next.js dan layanan Docker terkait; hindari mengirim kredensial
atau payload password Wi-Fi saat meminta bantuan.

## 7. Dokumentasi terkait

- [`panduan-mosquitto.md`](./panduan-mosquitto.md) — broker MQTT dan topik.
- [`panduan-nodered.md`](./panduan-nodered.md) — flow telemetri ke InfluxDB.
- [`panduan-docker.md`](./panduan-docker.md) — menjalankan layanan pendukung.
- [`topik-mqtt-dan-wiring.md`](./topik-mqtt-dan-wiring.md) — payload dan
  integrasi firmware.
