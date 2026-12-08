# Topik MQTT, skema InfluxDB, dan wiring

## Aliran data

```
DHT22 -> ESP32 --MQTT--> Broker --> Node-RED --HTTP--> InfluxDB --> Dashboard (Next.js) -> Browser
                   ^                                                    |
                   +------ perintah (mode, aktuator, threshold) <-------+  /api/control, /api/threshold
```

## Relay 4 channel

| Channel | Perangkat | Nama di dashboard dan MQTT | GPIO ESP32 (`config.h`) |
|---|---|---|---|
| IN1 / K1 | Mist maker | `mist` | 25 |
| IN2 / K2 | Fan | `fan` | 26 |
| IN3 / K3 | Buzzer | `buzzer` | 27 |
| IN4 / K4 | Kompresor | `kompresor` | 33 |

GPIO di atas hanya usulan; ubah di `config.h` bila rangkaian berbeda (hindari GPIO 0, 2, 5, 12, 15 karena dipakai saat boot).

## Perilaku kontrol

| Mode | Kompresor, fan, mist | Buzzer |
|---|---|---|
| AUTO | Mengikuti threshold, histeresis, dan jeda pengaman kompresor | Bunyi jika suhu atau kelembapan di luar threshold selama 60 detik; otomatis diam setelah 120 detik; bunyi lagi jika kondisi sempat normal lalu abnormal lagi |
| MANUAL | Mengikuti tombol ON/OFF masing-masing di dashboard (kompresor tetap menunggu jeda pengaman) | Mengikuti tombol di dashboard, tanpa alarm otomatis |
| SAFE (dipilih admin) | Semua mati | Mati |
| SAFE (otomatis, sensor gagal baca 5 kali berturut-turut) | Semua mati | Bunyi jika gangguan sensor bertahan 60 detik; berhenti saat sensor pulih (maksimal 120 detik) |

Setelah 5 pembacaan sensor gagal berturut-turut, ESP32 masuk SAFE. Buzzer menunggu gangguan sensor bertahan 60 detik sebelum berbunyi agar tidak langsung bunyi saat perangkat baru dinyalakan; buzzer berhenti saat sensor pulih atau setelah 120 detik. Alarm suhu/kelembapan mengikuti threshold yang diatur dari dashboard.

Threshold suhu dan kelembapan untuk kontrol kompresor, fan, mist, dan penanda kondisi abnormal diubah dari dashboard. Nilainya dikirim ke ESP32 lewat MQTT dan disimpan di memori ESP32, jadi tidak perlu upload ulang program.
Nilai 60 detik, 120 detik, histeresis, dan jeda kompresor ada di `config.h`.
Di mode MANUAL, perangkat dikendalikan secara terpisah; firmware tidak mewajibkan
fan, buzzer, atau mist maker dimatikan sebelum kompresor menyala. Kompresor
menunggu 30 detik setelah ESP32 baru menyala atau setelah kompresor dimatikan,
untuk mencegah nyala-mati cepat. Buzzer otomatis dapat menyala lagi di mode AUTO
atau SAFE otomatis jika kondisi alarm masih ada. Di AUTO, pilih MANUAL lalu
tekan OFF untuk menghentikannya. Jika SAFE otomatis aktif karena sensor gagal,
buzzer dikendalikan alarm dan akan berhenti saat sensor pulih atau setelah
120 detik.

## LCD 16x2

```
21.3°C 73.4%   [Wi-Fi]     baris 1: suhu, kelembapan, ikon Wi-Fi
14:05:09 AUTO  !           baris 2: jam (WIB), mode, "!" jika di luar threshold
```

- Ikon Wi-Fi: busur sinyal saat terhubung, busur bergaris miring saat terputus.
- Jam diambil dari NTP, jadi Wi-Fi harus punya akses internet. Sebelum tersinkron tampil `--:--:--`. Setelah sinkron, jam tetap jalan walau Wi-Fi putus.
- `SENSOR ERROR` tampil di baris 1 jika DHT22 gagal dibaca.

## Topik MQTT  (DEVICE_ID = andaliman01)

| Topik | Arah | Isi | Retained |
|---|---|---|---|
| `andaliman/andaliman01/data` | ESP32 -> broker | `{"suhu":21.3,"kelembapan":73.4}` tiap 5 detik | tidak |
| `andaliman/andaliman01/state` | ESP32 -> broker | Status empat aktuator, `kompresor_menunggu`, mode, dan alasan SAFE; dikirim saat berubah dan tiap 10 detik | tidak |
| `andaliman/andaliman01/status` | ESP32 / broker | `online` atau `offline` (Last Will) | ya |
| `andaliman/andaliman01/cmd/mode` | dashboard -> ESP32 | `{"mode":"AUTO"}` / `MANUAL` / `SAFE` | tidak |
| `andaliman/andaliman01/cmd/actuator` | dashboard -> ESP32 | `{"target":"kompresor","state":true}` (`buzzer`, `fan`, `mist`) | tidak |
| `andaliman/andaliman01/cmd/threshold` | dashboard -> ESP32 | `{"tmin":18,"tmax":24,"hmin":70,"hmax":85}` | ya |
| `andaliman/andaliman01/cmd/wifi` | dashboard -> ESP32 | `{"action":"scan","id":"ab12cd34"}` atau `{"action":"connect","ssid":"..","password":"..","id":"ab12cd34"}` | **tidak** (berisi password) |
| `andaliman/andaliman01/wifi` | ESP32 -> broker | `{"connected":1,"ssid":"..","rssi":-55,"ip":"..","hasil":"ok","target":"..","id":".."}` saat terhubung ke broker, saat ada hasil, dan tiap 15 detik | tidak |
| `andaliman/andaliman01/wifi/scan` | ESP32 -> broker | `{"id":"..","networks":[{"s":"nama","r":-55,"x":1}]}` (maks. 8 jaringan, sinyal terkuat dulu) | tidak |

Perintah mode dan aktuator sengaja tidak retained: setelah ESP32 restart ia kembali ke AUTO, bukan terjebak di MANUAL dengan relay menyala. Tombol aktuator hanya diterapkan firmware saat mode MANUAL; ESP32 segera mengirim status relay setelah menerima perintah. Status di dashboard mengikuti laporan ESP32 dan dianggap tidak tersedia jika laporan terakhir lebih dari 30 detik. Saat kompresor tertahan oleh jeda pengaman, field `kompresor_menunggu` membuat dashboard menampilkan status Waiting, bukan mengira kompresor mati atau perintah gagal. Status relay tetap merupakan laporan keluaran firmware, bukan pengukuran arus atau bukti bahwa beban listrik secara fisik menyala.
Threshold retained: ESP32 yang baru menyala langsung menerima nilai terakhir, dan juga menyimpannya di memorinya sendiri.

Node-RED memakai threshold retained itu untuk notifikasi Telegram. Telegram
mengirim alarm saat suhu/kelembapan keluar dari batas, pembaruan setiap 5 menit
selama kondisi abnormal bertahan (dengan nilai suhu dan kelembapan terbaru),
pesan pemulihan saat kembali normal, serta kabar saat status sensor dan salah
satu output relay berubah. Nilai awal flow adalah 18–24 °C dan 70–85% sampai
threshold retained dari dashboard diterima.

**Batas deteksi:** pesan perubahan relay hanya melaporkan status output yang
dikirim ESP32. Tanpa sensor arus/tegangan, kontak bantu, atau sensor putaran,
sistem tidak bisa menyatakan bahwa aktuator fisik rusak atau gagal menyala.
Sensor gagal dibaca dapat dideteksi terpisah: setelah lima kegagalan berturut-
turut firmware masuk SAFE otomatis, menyalakan output buzzer, dan Node-RED
mengirim peringatan Telegram. Wiring saat ini tidak memetakan lampu alarm
terpisah.

## Skema InfluxDB (dibaca dashboard, ditulis Node-RED)

| Measurement | Tag | Field |
|---|---|---|
| `environment` | `device_id` | `suhu` (float), `kelembapan` (float); Node-RED memberi timestamp milidetik agar pembacaan dalam detik yang sama tidak tertimpa |
| `environment_manual` | `device_id` | `suhu` (float), `kelembapan` (float); pembacaan manual yang ditulis melalui `dashboard-andaliman/scripts/write-manual-reading.mjs` |
| `actuator_state` | `device_id` | `kompresor`, `buzzer`, `fan`, `mist` (integer 0/1), `mode`, `safe_reason` (string); Node-RED memberi timestamp milidetik |
| `wifi_state` | `device_id` | `connected`, `rssi` (integer), `ssid`, `ip`, `hasil`, `target`, `id` (string) |
| `wifi_scan` | `device_id` | `networks` (string berisi JSON daftar jaringan), `id` (string) |

Jika bucket sebelumnya diisi `seed-influx.mjs`, tipe field-nya sudah sama dengan skema di atas, jadi tidak bentrok. Riwayat 24 jam dapat ditampilkan mentah; rentang 7 dan 30 hari dirata-ratakan agar respons dan grafik tetap ringan.
Data contoh itu tetap tercampur dengan data asli; hapus bucket atau buat bucket baru sebelum pengujian resmi.

Pembacaan manual yang benar-benar diukur bisa ditambahkan tanpa membuat ESP32 terlihat online:

```powershell
cd dashboard-andaliman
node --env-file=.env.local scripts/write-manual-reading.mjs 22.4 78.1
node --env-file=.env.local scripts/write-manual-reading.mjs 22.4 78.1 "2026-11-25T14:00:00+07:00"
```

Waktu boleh dihilangkan (menggunakan waktu sekarang) atau diberikan sebagai timestamp ISO untuk pengukuran historis yang benar-benar tercatat. Grafik menggabungkan data `environment` dari ESP32 dan `environment_manual` dari input manual. Grafik 7/30 hari hanya dapat menunjukkan riwayat yang memang sudah disimpan; data historis yang tidak pernah direkam tidak dibuat otomatis.

## Wi-Fi dari dashboard

Tombol Wi-Fi di bagian atas semua halaman dashboard menampilkan ikon Wi-Fi dengan tulisan **Connect** (perangkat terhubung dan mengirim data) atau **Disconnect** (tidak ada kabar dari perangkat). Jika admin membuka panel saat ESP32 online, perangkat langsung memindai dan menampilkan daftar jaringan terdekat. Admin memilih jaringan, memasukkan password jika terkunci, lalu menekan **Hubungkan**. Daftar dapat diperbarui dengan **Pindai ulang**. Akun viewer hanya melihat status.

```
Dashboard --cmd/wifi--> Mosquitto --> ESP32 (scan atau ganti Wi-Fi)
Dashboard <-- InfluxDB <-- Node-RED <-- wifi, wifi/scan <-- ESP32
```

Aturan keselamatan di ESP32 (`wifi_logic.h`, diuji di `test/`):
- Wi-Fi baru dipakai dan disimpan di memori ESP32 hanya jika ESP32 benar-benar terhubung ke Wi-Fi itu **dan** masih bisa menjangkau broker MQTT lewat jaringan itu.
- Jika password salah (20 detik) atau broker tidak terjangkau (30 detik), ESP32 kembali ke Wi-Fi sebelumnya, lalu melapor hasilnya ke dashboard (`gagal_wifi` atau `gagal_broker`).
- Wi-Fi yang tersimpan dipakai lebih dulu saat ESP32 menyala. Jika tidak terjangkau, ESP32 bergantian mencoba Wi-Fi di `config.h`.
- Selama pindah Wi-Fi, ESP32 terputus dari dashboard sekitar 5-60 detik. Kontrol AUTO tetap berjalan.
- Saat boot, koneksi Wi-Fi dan MQTT dimulai di latar belakang agar pembacaan sensor dan kontrol tidak menunggu jaringan.

Catatan:
- Dashboard hanya dapat mengirim perintah selama ESP32 terhubung ke broker MQTT. Jika ESP32 offline, gunakan setup portal lokal di bawah ini.
- ESP32 hanya mendeteksi Wi-Fi 2,4 GHz. Wi-Fi tersembunyi tidak muncul di daftar.
- Password Wi-Fi lewat broker. Di jaringan lokal dengan port 1883 tanpa TLS, ini tidak terenkripsi. Saat broker dipindah online, wajib TLS (port 8883).
- Wi-Fi dengan halaman login (hotel, kampus dengan captive portal) tidak bisa dipakai.
- `MQTT_HOST` harus berupa IP LAN PC/server Mosquitto yang dapat dijangkau ESP32. `localhost` dan `0.0.0.0` bukan alamat broker untuk ESP32; jika IP PC berubah, perbarui `config.h` atau atur DHCP reservation.

## Setup Wi-Fi lokal saat ESP32 offline

Jika ESP32 gagal terhubung ke Wi-Fi saat boot, ESP32 menyalakan access point sementara setelah 10 detik. Jika Wi-Fi atau broker MQTT terputus setelah perangkat pernah online, access point setup menyala setelah 60 detik offline. Fitur ini tidak memerlukan dashboard, broker MQTT, atau Node-RED untuk mengirim kredensial.

1. Buka Serial Monitor Arduino IDE pada 115200 baud.
2. Cari pesan `[WiFi] portal setup aktif`; catat nama jaringan `ANDALIMAN-SETUP-XXXX` dan password unik yang dicetak.
3. Hubungkan laptop/HP ke jaringan setup tersebut. Koneksi internet perangkat akan terputus sementara.
4. Buka `http://192.168.4.1`, tekan **Cari jaringan**, pilih Wi-Fi 2,4 GHz, isi password, lalu hubungkan.
5. Perangkat menguji Wi-Fi baru dan koneksi ke broker MQTT. Kredensial hanya disimpan jika keduanya berhasil. Jika gagal, Wi-Fi sebelumnya tetap dipakai dan portal tetap tersedia untuk percobaan ulang.

Setelah berhasil, portal setup dimatikan dan ESP32 kembali memakai Wi-Fi baru. Pastikan jaringan tersebut dapat menjangkau alamat `MQTT_HOST` di `config.h`; tanpa broker, perangkat tidak akan menyimpan Wi-Fi baru.

## Pin I2C

| Fungsi | GPIO |
|---|---|
| DATA DHT22 | 4 (default, dapat diubah di `config.h`) |
| SDA LCD | 21 |
| SCL LCD | 22 |

- Hubungkan DHT22 3-pin sesuai label pada modul: VCC ke 3V3, GND ke GND ESP32, dan DATA ke GPIO 4 (atau pin yang disetel pada `PIN_DHT22`).
- DHT22 dibaca setiap 2 detik; jangan percepat interval pembacaan di bawah batas sensor.
- Modul relay umumnya aktif LOW (`RELAY_ACTIVE_LOW 1`). Uji dulu tanpa beban: jika relay menyala saat seharusnya mati, ubah ke 0.
- Pastikan pemetaan K1–K4 dan GPIO sesuai tabel sebelum memberi daya ke beban.
- Beban AC kompresor dan mist maker dipasang lewat kontaktor/relay dengan rating serta pengaman yang sesuai arus beban; jangan mengandalkan relay kecil jika ratingnya tidak cukup.

## LCD I2C 5 V

Backpack LCD dengan VCC 5 V membuat pull-up SDA/SCL ikut ke 5 V, sedangkan GPIO ESP32 hanya 3,3 V.
Lewatkan SDA dan SCL LCD melalui level shifter I2C dua arah (sisi rendah 3,3 V ke ESP32, sisi tinggi 5 V ke LCD).

## Pengujian logika kontrol (tanpa ESP32)

```
cd firmware-esp32
g++ -std=c++17 -I. test/test_control.cpp -o test_control && ./test_control
```
Hasil yang diharapkan: semua pemeriksaan lulus (`Gagal: 0`). Skenario: histeresis, jeda kompresor, mist, buzzer (tunda, diam otomatis, dan gagal sensor saat boot), SAFE otomatis, MANUAL, luapan `millis()`, serta logika ganti Wi-Fi (berhasil, gagal, batas waktu) dan penyaringan hasil scan.
