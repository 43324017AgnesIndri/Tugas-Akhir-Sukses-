# Panduan Penjelasan Firmware ESP32 untuk Seminar

Dokumen ini menjelaskan implementasi firmware pada folder `firmware-esp32`.
Gunakan sebagai bahan belajar dan naskah bantu saat menjelaskan sistem; sesuaikan
bagian hasil pengujian dengan pengujian yang benar-benar sudah dilakukan pada alat.

## 1. Tujuan firmware

Firmware berjalan pada ESP32 dan bertugas untuk:

1. Membaca suhu dan kelembapan dari sensor DHT22.
2. Menentukan kondisi aktuator berdasarkan mode `AUTO`, `MANUAL`, atau `SAFE`.
3. Mengendalikan empat kanal relay: mist maker, fan, buzzer, dan kompresor.
4. Mengirim data dan status ke broker MQTT agar dapat diteruskan ke dashboard.
5. Menerima perintah mode, aktuator, threshold, dan pengaturan Wi-Fi dari dashboard.
6. Menampilkan informasi ringkas pada LCD 16x2.

Logika kontrol utama berada di ESP32. Dashboard dan broker mengirim perintah
serta menampilkan data, tetapi bukan pengendali langsung pin relay. Karena itu,
mode `AUTO` tetap dapat menjalankan kontrol lokal ketika koneksi internet atau
broker MQTT terputus.

## 2. Gambaran aliran sistem

```text
                         data sensor / status
DHT22 -> ESP32 --------------------------------> MQTT broker -> Node-RED -> InfluxDB -> Dashboard
           ^                                           |
           |                                           |
           +-------------- perintah dashboard <--------+
           |
           +--> logika kontrol --> relay --> aktuator
           |
           +--> LCD 16x2
```

Aliran kendali lokal:

```text
DHT22 -> validasi pembacaan -> ControlLogic -> keluaran relay
```

Aliran perintah manual:

```text
Dashboard -> API dashboard -> MQTT -> ESP32 -> ControlLogic -> relay
```

Node-RED meneruskan dan menyimpan data, sedangkan InfluxDB menyimpan riwayat.
ESP32 tetap menghitung keputusan `AUTO` secara lokal.

## 3. Susunan berkas firmware

| Berkas | Tanggung jawab |
|---|---|
| [`firmware-esp32.ino`](../firmware-esp32/firmware-esp32.ino) | Program utama, `setup()`, `loop()`, membaca sensor, memanggil kontrol dan layanan komunikasi. |
| [`config.h`](../firmware-esp32/config.h) | Pin, jaringan, broker, interval, threshold awal, jeda kompresor, dan pengaturan alarm. |
| [`sensor.h`](../firmware-esp32/sensor.h) | Inisialisasi dan validasi pembacaan DHT22. |
| [`control_logic.h`](../firmware-esp32/control_logic.h) | Logika mode, threshold, histeresis, alarm, dan pengaman kompresor. File ini tidak bergantung pada Arduino agar logikanya dapat diuji dengan C++ biasa. |
| [`actuator.h`](../firmware-esp32/actuator.h) | Menerjemahkan keluaran logika menjadi level GPIO relay, termasuk relay aktif-LOW. |
| [`mqtt_client.h`](../firmware-esp32/mqtt_client.h) | Koneksi MQTT, subscribe perintah, validasi pesan, serta publikasi data/status. |
| [`wifi_manager.h`](../firmware-esp32/wifi_manager.h) | Koneksi dan pemulihan Wi-Fi, pemindaian jaringan, pergantian Wi-Fi, serta portal setup lokal. |
| [`wifi_logic.h`](../firmware-esp32/wifi_logic.h) | Aturan pergantian Wi-Fi dan validasi jaringan yang bisa diuji tanpa perangkat ESP32. |
| [`waktu.h`](../firmware-esp32/waktu.h) | Sinkronisasi jam melalui NTP dan penyediaan waktu lokal WIB. |
| [`display.h`](../firmware-esp32/display.h) | Tampilan suhu, kelembapan, waktu, mode, kondisi abnormal, dan status Wi-Fi pada LCD. |
| [`test_control.cpp`](../firmware-esp32/test/test_control.cpp) | Uji logika kontrol, alarm, mapping pin, dan aturan pergantian Wi-Fi tanpa mengakses hardware. |

## 4. Perangkat keras dan pemetaan pin

Pemetaan firmware saat ini mengikuti wiring yang disampaikan untuk alat:

| Kanal relay | Perangkat | Nama logika/MQTT | GPIO ESP32 |
|---|---|---|---:|
| IN1 / K1 | Mist maker | `mist` | 25 |
| IN2 / K2 | Fan | `fan` | 26 |
| IN3 / K3 | Buzzer | `buzzer` | 27 |
| IN4 / K4 | Kompresor | `kompresor` | 33 |

Pin lain:

| Perangkat | Pin |
|---|---:|
| DATA DHT22 | GPIO 4 |
| SDA LCD I2C | GPIO 21 |
| SCL LCD I2C | GPIO 22 |

Modul relay yang digunakan diasumsikan aktif-LOW (`RELAY_ACTIVE_LOW 1`):
GPIO `LOW` berarti relay ON dan GPIO `HIGH` berarti relay OFF. Hal ini berbeda
dengan arti logika program (`true` berarti aktuator diminta ON); `actuator.h`
melakukan konversi level tersebut.

Saat mulai menyala, firmware menulis level OFF sebelum pin diatur sebagai output.
Tujuannya mengurangi kemungkinan relay aktif sesaat ketika ESP32 boot. Ini bukan
pengganti pemeriksaan rangkaian atau pengaman listrik.

## 5. Urutan kerja program

### Saat perangkat menyala (`setup()`)

1. Semua keluaran relay diatur ke OFF terlebih dahulu.
2. Serial Monitor, sensor DHT22, dan logika kontrol diinisialisasi.
3. Threshold dimuat dari memori nonvolatile ESP32; jika belum ada, firmware memakai nilai awal.
4. LCD diinisialisasi jika `USE_LCD` aktif.
5. Wi-Fi tersimpan dimuat; jika tidak ada, firmware memakai konfigurasi awal di `config.h`.
6. Koneksi Wi-Fi dan MQTT dimulai.

Mode awal adalah `AUTO`; keluaran dimulai OFF. Jika kompresor perlu menyala saat
boot, pengaman tetap menahannya sampai jeda minimum kompresor terpenuhi.

### Pada setiap putaran (`loop()`)

Firmware menjalankan layanan Wi-Fi dan MQTT, memproses perintah yang masuk,
dan membaca sensor kira-kira setiap 2 detik. Logika kontrol kemudian dievaluasi
setiap putaran loop menggunakan nilai sensor terakhir. Jika perintah dashboard
masuk, keluaran logika dapat diperbarui segera tanpa memaksa pembacaan DHT22
tambahan. Dengan begitu interval minimum sensor tetap terjaga.

1. Pembacaan DHT22 diperiksa validitasnya.
2. `ControlLogic` memilih keluaran yang diinginkan.
3. `actuatorApply()` menerapkan keluaran tersebut pada GPIO relay.
4. LCD diperbarui setiap 1 detik.
5. Data sensor dipublikasikan kira-kira setiap 5 detik bila pembacaan valid.
6. Status aktuator dipublikasikan ketika berubah, setelah koneksi tersambung,
   atau secara berkala setiap 10 detik.
7. Status Wi-Fi dikirim setiap 15 detik atau saat ada perubahan penting.

Angka interval tersebut dikonfigurasi di `config.h`.

## 6. Validasi sensor dan pengendalian otomatis

`sensorRead()` menerima pembacaan jika suhu dan kelembapan berupa angka yang
valid, suhu berada pada -40 sampai 80 °C, dan kelembapan pada 0 sampai 100%.
Nilai di luar rentang atau nilai gagal dari pustaka DHT ditandai sebagai
pembacaan gagal.

Threshold awal di `config.h`:

| Parameter | Nilai awal |
|---|---:|
| Suhu minimum | 18 °C |
| Suhu maksimum | 24 °C |
| Kelembapan minimum | 70% |
| Kelembapan maksimum | 85% |

Threshold juga dapat diperbarui dari dashboard dan disimpan pada memori ESP32
agar tetap tersedia setelah restart.

### Mode AUTO

Pada mode ini, keputusan diambil dari sensor dan threshold:

| Perangkat | Aturan dasar |
|---|---|
| Kompresor | Diminta ON saat suhu lebih tinggi dari threshold maksimum. |
| Mist maker | Diminta ON saat kelembapan lebih rendah dari threshold minimum. |
| Fan | Ikut ON bersama kompresor atau mist maker, serta menyala saat kelembapan terlalu tinggi. |
| Buzzer | Alarm jika suhu atau kelembapan berada di luar threshold cukup lama. |

Untuk konfigurasi awal, kompresor mulai diminta ON jika suhu di atas 24 °C dan
mist maker mulai diminta ON jika kelembapan di bawah 70%. Fan juga dapat aktif
bersama keduanya untuk sirkulasi udara.

### Histeresis

Histeresis mencegah relay berulang kali ON/OFF ketika nilai sensor berada dekat
threshold. Nilai awalnya 1 °C untuk suhu dan 3% untuk kelembapan:

- Kompresor yang sudah ON tetap bekerja sampai suhu mencapai 23 °C atau lebih rendah
  (24 °C dikurangi 1 °C).
- Mist maker yang sudah ON tetap bekerja sampai kelembapan mencapai 73% atau lebih
  (70% ditambah 3%).
- Fan untuk kondisi kelembapan tinggi dapat tetap ON sampai kelembapan turun ke
  82% atau lebih rendah (85% dikurangi 3%).

Nilai tepat di threshold tidak dianggap melewati batas alarm; kondisi abnormal
menggunakan perbandingan lebih besar atau lebih kecil, bukan sama dengan.

### Jeda pengaman kompresor

Firmware memberi jeda minimum setelah ESP32 baru menyala dan setelah kompresor
dimatikan. Nilai saat ini di `config.h` adalah 30 detik. Permintaan ON selama
jeda ditahan sementara; aktuator lain tidak diwajibkan mati oleh logika program.

Nilai 30 detik adalah nilai konfigurasi proyek, bukan jaminan sesuai untuk semua
kompresor. Periksa lembar data kompresor dan gunakan jeda yang direkomendasikan
pabrik. Komentar konfigurasi menyebut 180 detik (3 menit) sebagai pilihan yang
lebih aman untuk kompresor sungguhan bila memang sesuai spesifikasi perangkat.

### Mode MANUAL

Pada mode `MANUAL`, dashboard dapat meminta ON atau OFF untuk setiap aktuator
secara terpisah. Firmware hanya menerima perintah aktuator jika mode yang berlaku
adalah MANUAL. Pengaman jeda kompresor tetap berlaku, termasuk pada mode ini.

Saat masuk MANUAL dari mode lain, keadaan keluaran saat itu dipertahankan agar
aktuator tidak berubah mendadak. Setelah itu perintah dashboard mengatur
keluaran yang dipilih. Alarm otomatis tidak berjalan di MANUAL; buzzer mengikuti
perintah manual.

### Mode SAFE

- **SAFE dipilih pengguna:** semua aktuator dimatikan termasuk buzzer.
- **SAFE otomatis:** setelah 5 pembacaan sensor berturut-turut gagal, semua
  aktuator lain dimatikan. Buzzer menunggu kondisi sensor gagal berlangsung
  60 detik sebelum berbunyi. Alarm berhenti ketika sensor pulih atau setelah
  maksimum 120 detik bunyi.

Jika sensor pulih dari SAFE otomatis, firmware kembali ke mode yang dipilih
pengguna. SAFE otomatis mengalahkan pilihan mode pengguna selama sensor belum
pulih.

### Perilaku buzzer

Pada mode AUTO, kondisi alarm adalah suhu di luar rentang atau kelembapan di luar
rentang. Kondisi harus bertahan selama 60 detik sebelum buzzer menyala. Setelah
buzzer berbunyi selama maksimum 120 detik, buzzer diam selama kondisi abnormal
belum pulih. Bila kondisi kembali normal lalu abnormal lagi, siklus alarm dapat
dimulai kembali.

Ini mencegah buzzer berbunyi sesaat saat perangkat baru dinyalakan. Pada SAFE
otomatis, buzzer menggunakan penundaan 60 detik untuk memberi kesempatan sensor
pulih terlebih dahulu.

## 7. Perintah dashboard dan MQTT

ESP32 berlangganan topik perintah untuk mode, aktuator, threshold, dan Wi-Fi.
Contoh payload berikut bersifat ilustrasi:

| Fungsi | Topik | Contoh isi |
|---|---|---|
| Data sensor | `andaliman/andaliman01/data` | `{"suhu":21.3,"kelembapan":73.4}` |
| Status aktuator dan mode | `andaliman/andaliman01/state` | `{"kompresor":0,"buzzer":0,"fan":0,"mist":0,"mode":"AUTO","safe_reason":""}` |
| Status perangkat | `andaliman/andaliman01/status` | `online` atau `offline` |
| Perintah mode | `andaliman/andaliman01/cmd/mode` | `{"mode":"MANUAL"}` |
| Perintah aktuator | `andaliman/andaliman01/cmd/actuator` | `{"target":"fan","state":true}` |
| Ubah threshold | `andaliman/andaliman01/cmd/threshold` | `{"tmin":18,"tmax":24,"hmin":70,"hmax":85}` |
| Permintaan Wi-Fi | `andaliman/andaliman01/cmd/wifi` | aksi scan atau connect |
| Status Wi-Fi | `andaliman/andaliman01/wifi` | koneksi, SSID, sinyal, IP, dan hasil percobaan |
| Hasil scan Wi-Fi | `andaliman/andaliman01/wifi/scan` | daftar jaringan yang ditemukan |

Nama perangkat (`DEVICE_ID`) harus sama dengan konfigurasi dashboard dan alur
Node-RED. Perintah mode dan aktuator tidak retained agar perintah lama tidak
terulang otomatis setelah ESP32 restart. Threshold retained agar perangkat dapat
menerima nilai terakhir setelah tersambung kembali. Status koneksi memakai Last
Will broker untuk melaporkan `offline` jika koneksi MQTT terputus mendadak.

Alur perintah aktuator adalah:

1. Dashboard mengirim permintaan melalui API.
2. API menerbitkan pesan ke broker.
3. ESP32 menerima pesan MQTT dan memeriksa format serta target aktuator.
4. Firmware memeriksa mode; perintah ON/OFF hanya diterapkan pada MANUAL.
5. `ControlLogic` memperbarui keadaan, lalu relay diperbarui.
6. ESP32 mengirim status aktual keluaran logika ke topik `state`.

Status yang dikirim menunjukkan **perintah keluaran firmware**, bukan hasil
pengukuran arus atau bukti bahwa motor kompresor, fan, maupun mist maker secara
fisik benar-benar beroperasi. Untuk mengetahui kegagalan beban diperlukan
umpan balik tambahan seperti sensor arus, kontak bantu, atau sensor putaran.

## 8. Wi-Fi, pemulihan jaringan, dan waktu

Wi-Fi yang terakhir berhasil dipilih disimpan di memori nonvolatile ESP32.
Pergantian jaringan melalui dashboard tidak langsung disimpan: firmware
menyimpan jaringan baru hanya jika ESP32 berhasil tersambung ke jaringan
tersebut **dan** berhasil terhubung ke broker MQTT. Jika koneksi Wi-Fi gagal
dalam 20 detik atau broker tidak terjangkau dalam 30 detik, firmware kembali
mencoba jaringan sebelumnya.

Jika Wi-Fi tidak tersedia, perangkat dapat membuka portal setup sementara:

1. Hubungkan ponsel atau komputer ke SSID setup yang diumumkan Serial Monitor.
2. Buka `http://192.168.4.1`.
3. Pindai jaringan, pilih Wi-Fi 2,4 GHz, lalu masukkan password.
4. Firmware menguji Wi-Fi dan broker sebelum menyimpan konfigurasi.

Nama dan password portal dibuat oleh perangkat; gunakan nilai yang tampil pada
Serial Monitor saat setup dan jangan memasukkannya ke slide seminar.

Jam diperoleh dari server NTP setelah Wi-Fi tersedia. Zona waktu disetel ke WIB
(UTC+7). Sebelum sinkronisasi pertama, LCD menampilkan `--:--:--`. Setelah
tersinkron, jam dapat tetap berjalan sementara koneksi Wi-Fi terputus.

## 9. Tampilan LCD

LCD 16x2 menampilkan:

- Baris pertama: suhu dan kelembapan, atau `SENSOR ERROR` jika pembacaan gagal.
- Ikon di sisi kanan baris pertama: Wi-Fi tersambung atau terputus.
- Baris kedua: jam WIB dan mode kontrol.
- Tanda `!`: kondisi abnormal menurut sensor atau kegagalan sensor.

LCD memakai I2C pada GPIO 21 (SDA) dan GPIO 22 (SCL). Jika backpack LCD diberi
daya 5 V, jalur I2C harus memakai level shifter agar GPIO ESP32 yang 3,3 V tidak
menerima pull-up 5 V.

## 10. Konfigurasi yang perlu dipahami

Pengaturan penting berada di [`config.h`](../firmware-esp32/config.h):

| Parameter | Nilai saat ini | Arti |
|---|---:|---|
| `SENSOR_INTERVAL_MS` | 2000 ms | Periode baca sensor dan jalankan kontrol. |
| `DATA_INTERVAL_MS` | 5000 ms | Periode kirim data sensor bila valid. |
| `STATE_INTERVAL_MS` | 10000 ms | Pengiriman status berkala, selain saat berubah. |
| `KOMPRESOR_MIN_OFF_MS` | 30000 ms | Jeda minimum kompresor setelah startup atau dimatikan. |
| `SENSOR_GAGAL_BATAS` | 5 | Jumlah kegagalan beruntun sebelum SAFE otomatis. |
| `BUZZER_TUNDA_MS` | 60000 ms | Durasi abnormal sebelum alarm berbunyi. |
| `BUZZER_MAKS_MS` | 120000 ms | Durasi maksimum bunyi sebelum alarm diam otomatis. |
| `RELAY_ACTIVE_LOW` | 1 | Level LOW mengaktifkan relay. |

Jangan menyalin password Wi-Fi atau MQTT dari file konfigurasi ke dokumen
seminar, gambar, rekaman layar, atau repository publik. Untuk penggunaan di luar
jaringan lokal, aktifkan TLS dengan sertifikat CA yang benar; `setInsecure()`
bukan verifikasi identitas broker.

## 11. Penyimpanan dan kondisi restart

- Threshold terakhir disimpan di NVS ESP32 dan dimuat kembali setelah restart.
- Wi-Fi terakhir yang berhasil diuji juga disimpan di NVS.
- Mode dan status aktuator tidak disimpan sebagai perintah retained. Setelah
  restart, firmware memulai kontrol dalam mode AUTO dengan keluaran awal OFF.
- Status sensor, Wi-Fi, dan relay yang dilaporkan ke dashboard berasal dari
  pembacaan atau keluaran firmware saat itu.

## 12. Pengujian dan batasan sistem

Tes [`test_control.cpp`](../firmware-esp32/test/test_control.cpp) dirancang
untuk dijalankan di komputer biasa karena `control_logic.h` dan `wifi_logic.h`
tidak memerlukan fungsi Arduino. Tes mencakup histeresis, jeda kompresor,
perintah MANUAL, SAFE, penundaan buzzer, pemulihan sensor, overflow waktu,
pemetaan pin, validasi SSID/password, dan pergantian Wi-Fi.

Perintah uji dari folder `firmware-esp32`:

```powershell
g++ -std=c++17 -I. test/test_control.cpp -o test_control.exe
.\test_control.exe
```

Tes logika ini tidak menggantikan pengujian pada ESP32 dan relay fisik. Sebelum
menguji beban:

- Cocokkan kembali K1–K4 dengan kabel dan GPIO sebenarnya.
- Uji logika ON/OFF relay tanpa beban tegangan tinggi terlebih dahulu.
- Pastikan relay atau kontaktor memiliki rating dan proteksi yang sesuai untuk
  arus start kompresor dan beban listrik lainnya.
- Tentukan jeda kompresor berdasarkan spesifikasi pabrikan, bukan hanya nilai
  contoh dalam program.

## 13. Naskah singkat untuk presentasi

> “Firmware ini berjalan pada ESP32 dan berfungsi sebagai pengendali lokal
> sistem monitoring suhu dan kelembapan. Sensor DHT22 dibaca setiap dua detik,
> lalu nilainya divalidasi sebelum dipakai. Pada mode AUTO, ESP32 mengendalikan
> kompresor, fan, dan mist maker berdasarkan threshold. Histeresis digunakan
> agar relay tidak sering berubah ketika nilai berada dekat batas.
>
> “Mode MANUAL menerima perintah ON/OFF dari dashboard melalui MQTT, tetapi
> perintah aktuator hanya berlaku jika perangkat berada pada mode MANUAL.
> Mode SAFE mematikan aktuator ketika dipilih pengguna, dan juga aktif otomatis
> setelah lima pembacaan sensor gagal berturut-turut. Jika sensor gagal,
> buzzer menunggu satu menit sebelum berbunyi agar tidak langsung menyala saat
> perangkat baru boot.
>
> “Data suhu, kelembapan, dan status relay dikirim lewat MQTT untuk ditampilkan
> dan disimpan oleh layanan dashboard. Logika AUTO tetap berjalan di ESP32
> walaupun jaringan terputus. Status relay yang ditampilkan adalah status
> keluaran perintah; untuk memastikan beban fisik benar-benar bekerja,
> dibutuhkan sensor umpan balik tambahan.”

## 14. Pertanyaan seminar yang mungkin muncul

**Mengapa kontrol AUTO diletakkan di ESP32, bukan di dashboard?**  
Agar kontrol dasar tetap berjalan lokal ketika dashboard, internet, atau broker
tidak dapat dijangkau. Dashboard dipakai untuk pemantauan dan pengiriman
konfigurasi/perintah.

**Mengapa ada histeresis?**  
Supaya aktuator tidak berulang kali hidup dan mati ketika suhu atau kelembapan
berfluktuasi kecil di sekitar satu threshold.

**Mengapa kompresor tidak langsung menyala?**  
Firmware menerapkan jeda minimum setelah startup dan setelah kompresor dimatikan
untuk menghindari siklus nyala-mati cepat. Nilai harus disesuaikan dengan
rekomendasi pabrikan kompresor.

**Mengapa buzzer tidak langsung berbunyi saat ESP32 dinyalakan?**  
Alarm hanya aktif setelah kondisi abnormal bertahan 60 detik. Pada kasus sensor
gagal, firmware juga menunggu 60 detik setelah SAFE otomatis aktif agar ada
waktu untuk sensor pulih.

**Apakah dashboard membuktikan kompresor atau fan benar-benar berputar?**  
Belum. Dashboard menampilkan status keluaran relay yang dilaporkan ESP32.
Pengukuran arus, kontak bantu, atau sensor putaran diperlukan untuk memastikan
beban fisik bekerja.

**Apa yang terjadi jika Wi-Fi putus?**  
Kontrol AUTO lokal tetap berjalan. Dashboard tidak dapat mengirim perintah
selama ESP32 tidak tersambung ke broker. Firmware mencoba koneksi kembali dan
menyediakan portal setup lokal sebagai jalur pemulihan.

**Apa keterbatasan yang perlu disebutkan?**  
Sistem bergantung pada satu sensor DHT22 untuk keputusan lingkungan dan belum
memiliki umpan balik arus/putaran pada semua aktuator. Karena itu, validasi
kalibrasi sensor dan pengujian listrik tetap diperlukan.

## Ringkasan angka utama

- Baca sensor: setiap 2 detik.
- Kirim data sensor: setiap 5 detik bila pembacaan valid.
- Threshold awal: 18–24 °C dan 70–85%.
- Gagal sensor berturut-turut menuju SAFE otomatis: 5 kali.
- Jeda alarm buzzer: 60 detik.
- Batas bunyi buzzer: 120 detik.
- Jeda kompresor saat ini: 30 detik; sesuaikan dengan spesifikasi pabrikan.
- Relay: K1 mist maker, K2 fan, K3 buzzer, K4 kompresor.
