// Uji logika control_logic.h di komputer biasa (tanpa ESP32).
// Dari folder firmware-esp32:  g++ -std=c++17 -I. test/test_control.cpp -o test_control && ./test_control
#include <cstdio>
#include <cmath>
#include <string>
#include "config.h"
#include "control_logic.h"
#include "wifi_logic.h"

static int gagal = 0, lulus = 0;
#define CEK(kondisi, pesan)                                          \
  do {                                                               \
    if (kondisi) { lulus++; }                                        \
    else { gagal++; std::printf("GAGAL: %s (baris %d)\n", pesan, __LINE__); } \
  } while (0)

static const ControlSettings CFG = {1.0f, 3.0f, 30000, 5, 60000, 120000};
static const Thresholds TH = {18, 24, 70, 85};

static ControlLogic baru(uint32_t t0) {
  ControlLogic c(CFG);
  c.begin(t0, TH);
  return c;
}

int main() {
  // 1) Kompresor menunggu jeda setelah ESP32 baru menyala
  {
    ControlLogic c = baru(0);
    c.update(1000, true, 26.0f, 78.0f);
    CEK(!c.out(ACT_KOMPRESOR), "kompresor belum boleh nyala 1 detik setelah boot");
    CEK(c.kompresorMenunggu(), "kompresor ditandai menunggu");
    c.update(29000, true, 26.0f, 78.0f);
    CEK(!c.out(ACT_KOMPRESOR), "kompresor masih menunggu di detik 29");
    c.update(30000, true, 26.0f, 78.0f);
    CEK(c.out(ACT_KOMPRESOR), "kompresor nyala setelah 30 detik");
    CEK(c.out(ACT_FAN), "fan ikut nyala bersama kompresor");
  }

  // 2) Histeresis suhu + jeda sebelum nyala lagi
  {
    ControlLogic c = baru(0);
    c.update(40000, true, 25.0f, 78.0f);
    CEK(c.out(ACT_KOMPRESOR), "kompresor nyala saat suhu 25 > 24");
    c.update(41000, true, 23.5f, 78.0f);
    CEK(c.out(ACT_KOMPRESOR), "kompresor tetap nyala di 23,5 (histeresis)");
    c.update(42000, true, 23.0f, 78.0f);
    CEK(!c.out(ACT_KOMPRESOR), "kompresor mati di 23,0 (<= tmax - 1)");
    c.update(43000, true, 25.0f, 78.0f);
    CEK(!c.out(ACT_KOMPRESOR), "kompresor tidak langsung nyala lagi");
    c.update(71999, true, 25.0f, 78.0f);
    CEK(!c.out(ACT_KOMPRESOR), "masih menunggu 29,9 detik setelah mati");
    c.update(72000, true, 25.0f, 78.0f);
    CEK(c.out(ACT_KOMPRESOR), "nyala lagi tepat 30 detik setelah mati");
  }

  // 3) Mist maker + histeresis kelembapan, fan ikut
  {
    ControlLogic c = baru(0);
    c.update(1000, true, 21.0f, 69.0f);
    CEK(c.out(ACT_MIST), "mist nyala saat kelembapan 69 < 70");
    CEK(c.out(ACT_FAN), "fan ikut nyala bersama mist");
    c.update(2000, true, 21.0f, 71.0f);
    CEK(c.out(ACT_MIST), "mist tetap nyala di 71 (histeresis 3: mati di >= 73)");
    c.update(3000, true, 21.0f, 73.0f);
    CEK(!c.out(ACT_MIST), "mist mati di 73");
    CEK(!c.out(ACT_FAN), "fan mati karena tidak ada alasan lagi");
  }

  // 4) Kelembapan terlalu tinggi: fan nyala (dengan histeresis), mist tidak
  {
    ControlLogic c = baru(0);
    c.update(1000, true, 21.0f, 86.0f);
    CEK(c.out(ACT_FAN) && !c.out(ACT_MIST), "fan nyala saat kelembapan 86 > 85");
    c.update(2000, true, 21.0f, 83.0f);
    CEK(c.out(ACT_FAN), "fan tetap nyala di 83 (histeresis)");
    c.update(3000, true, 21.0f, 82.0f);
    CEK(!c.out(ACT_FAN), "fan mati di 82");
  }

  // 5) Kondisi normal: semua mati
  {
    ControlLogic c = baru(0);
    c.update(50000, true, 21.0f, 78.0f);
    CEK(!c.out(ACT_KOMPRESOR) && !c.out(ACT_FAN) && !c.out(ACT_MIST), "semua mati saat normal");
  }

  // 6) Sensor gagal: tahan keadaan, lalu SAFE otomatis, lalu pulih
  {
    ControlLogic c = baru(0);
    c.update(40000, true, 25.0f, 78.0f);
    CEK(c.out(ACT_KOMPRESOR), "persiapan: kompresor nyala");
    for (int i = 1; i <= 4; i++) c.update(40000 + i * 1000, false, NAN, NAN);
    CEK(c.mode() == MODE_AUTO && c.out(ACT_KOMPRESOR), "4 kali gagal: masih AUTO dan keadaan ditahan");
    c.update(45000, false, NAN, NAN);
    CEK(c.mode() == MODE_SAFE && c.autoSafe(), "5 kali gagal: masuk SAFE otomatis");
    CEK(!c.out(ACT_KOMPRESOR) && !c.out(ACT_FAN) && !c.out(ACT_MIST), "SAFE mematikan semua");
    c.update(46000, true, 21.0f, 78.0f);
    CEK(c.mode() == MODE_AUTO && !c.autoSafe(), "sensor pulih: kembali AUTO");
  }

  // 7) SAFE pilihan pengguna mematikan semua walau kondisi buruk
  {
    ControlLogic c = baru(0);
    c.update(40000, true, 25.0f, 60.0f);
    CEK(c.out(ACT_KOMPRESOR) && c.out(ACT_MIST), "persiapan: kompresor dan mist nyala");
    c.setMode(MODE_SAFE);
    c.update(41000, true, 25.0f, 60.0f);
    CEK(!c.out(ACT_KOMPRESOR) && !c.out(ACT_FAN) && !c.out(ACT_MIST), "SAFE: semua mati");
    c.update(100000, true, 25.0f, 60.0f);
    CEK(!c.out(ACT_KOMPRESOR), "SAFE: tetap mati walau suhu tinggi");
  }

  // 8) MANUAL: keadaan dipertahankan saat masuk, lalu menurut perintah
  {
    ControlLogic c = baru(0);
    c.update(40000, true, 25.0f, 78.0f);
    c.setMode(MODE_MANUAL);
    c.update(41000, true, 21.0f, 78.0f);
    CEK(c.out(ACT_KOMPRESOR) && c.out(ACT_FAN), "MANUAL: keadaan sebelumnya dipertahankan");
    c.setManual(ACT_KOMPRESOR, false);
    c.update(42000, true, 21.0f, 78.0f);
    CEK(!c.out(ACT_KOMPRESOR) && c.out(ACT_FAN), "MANUAL: kompresor dimatikan, fan tetap");
    c.setManual(ACT_KOMPRESOR, true);
    c.update(43000, true, 21.0f, 78.0f);
    CEK(!c.out(ACT_KOMPRESOR), "MANUAL: kompresor tetap menunggu jeda pengaman");
    c.update(72000, true, 21.0f, 78.0f);
    CEK(c.out(ACT_KOMPRESOR), "MANUAL: kompresor nyala setelah jeda");
    c.setManual(ACT_MIST, true);
    c.update(73000, true, 21.0f, 95.0f);
    CEK(c.out(ACT_MIST), "MANUAL: mist nyala walau kelembapan tinggi (tanpa histeresis)");
  }

  // 9) MANUAL dari SAFE dimulai dengan semua mati
  {
    ControlLogic c = baru(0);
    c.update(40000, true, 25.0f, 78.0f);
    c.setMode(MODE_SAFE);
    c.update(41000, true, 25.0f, 78.0f);
    c.setMode(MODE_MANUAL);
    c.update(42000, true, 25.0f, 78.0f);
    CEK(!c.out(ACT_KOMPRESOR) && !c.out(ACT_FAN) && !c.out(ACT_MIST), "SAFE -> MANUAL: mulai dari semua mati");
  }

  // 10) millis() melewati batas 32-bit
  {
    uint32_t t0 = 0xFFFFFF00u;  // 256 ms sebelum luapan
    ControlLogic c = baru(t0);
    c.update(t0 + 1000, true, 26.0f, 78.0f);
    CEK(!c.out(ACT_KOMPRESOR), "luapan: belum 30 detik");
    c.update(t0 + 30000u, true, 26.0f, 78.0f);  // melewati 2^32
    CEK(c.out(ACT_KOMPRESOR), "luapan: nyala setelah 30 detik walau millis() berputar");
  }

  // 11) Perubahan threshold langsung berlaku
  {
    ControlLogic c = baru(0);
    c.update(50000, true, 25.0f, 78.0f);
    CEK(c.out(ACT_KOMPRESOR), "persiapan: nyala di 25 dengan tmax 24");
    c.setThresholds({18, 30, 70, 85});
    c.update(51000, true, 25.0f, 78.0f);
    CEK(!c.out(ACT_KOMPRESOR), "tmax dinaikkan ke 30: kompresor mati");
  }


  // 12) Buzzer: kondisi di luar threshold harus bertahan, lalu diam otomatis
  {
    ControlLogic c = baru(0);
    c.update(40000, true, 41.0f, 59.0f);   // kondisi alarm mulai di detik 40
    CEK(c.kondisiAbnormal(), "kondisi abnormal terdeteksi");
    CEK(!c.out(ACT_BUZZER), "buzzer belum bunyi saat kondisi baru muncul");
    c.update(99000, true, 41.0f, 59.0f);
    CEK(!c.out(ACT_BUZZER), "buzzer belum bunyi di detik 59 (tunda 60 detik)");
    c.update(100000, true, 41.0f, 59.0f);
    CEK(c.out(ACT_BUZZER), "buzzer bunyi setelah abnormal 60 detik");
    c.update(219000, true, 41.0f, 59.0f);
    CEK(c.out(ACT_BUZZER), "buzzer masih bunyi di detik 119 sejak mulai");
    c.update(220000, true, 41.0f, 59.0f);
    CEK(!c.out(ACT_BUZZER), "buzzer diam otomatis setelah 120 detik");
    c.update(400000, true, 41.0f, 59.0f);
    CEK(!c.out(ACT_BUZZER) && c.kondisiAbnormal(), "tetap diam selama kondisi belum normal");
    c.update(401000, true, 21.0f, 78.0f);
    CEK(!c.kondisiAbnormal(), "kondisi normal: tanda abnormal hilang");
    c.update(402000, true, 41.0f, 59.0f);
    c.update(461999, true, 41.0f, 59.0f);
    CEK(!c.out(ACT_BUZZER), "abnormal lagi: menunggu tunda 60 detik dari awal");
    c.update(462000, true, 41.0f, 59.0f);
    CEK(c.out(ACT_BUZZER), "abnormal lagi: bunyi lagi setelah 60 detik");
  }

  // 13) Semua kondisi di luar threshold memicu alarm; kondisi tepat di batas tetap normal
  {
    const float suhu[] = {17.0f, 25.0f, 21.0f, 21.0f};
    const float lembap[] = {78.0f, 78.0f, 69.0f, 86.0f};
    const char* pesan[] = {"suhu rendah", "suhu tinggi", "kelembapan rendah", "kelembapan tinggi"};
    for (int i = 0; i < 4; i++) {
      ControlLogic c = baru(0);
      c.update(0, true, suhu[i], lembap[i]);
      c.update(59999, true, suhu[i], lembap[i]);
      CEK(!c.out(ACT_BUZZER), "alarm menunggu kondisi abnormal 60 detik");
      c.update(60000, true, suhu[i], lembap[i]);
      CEK(c.out(ACT_BUZZER), pesan[i]);
    }

    ControlLogic batas = baru(0);
    batas.update(0, true, 18.0f, 70.0f);
    batas.update(60000, true, 24.0f, 85.0f);
    CEK(!batas.out(ACT_BUZZER), "nilai tepat pada batas tidak memicu buzzer");
  }

  // 14) Sensor gagal saat boot: SAFE otomatis, buzzer menunggu, lalu mati saat sensor pulih
  {
    ControlLogic c = baru(0);
    for (int i = 0; i < 5; i++) c.update(i * 2000, false, NAN, NAN);
    CEK(c.mode() == MODE_SAFE, "5 kali gagal sejak boot: masuk SAFE otomatis");
    CEK(!c.out(ACT_BUZZER), "baru masuk SAFE: buzzer belum langsung bunyi");
    CEK(!c.out(ACT_KOMPRESOR) && !c.out(ACT_FAN) && !c.out(ACT_MIST), "SAFE otomatis: aktuator lain mati");
    c.update(67999, false, NAN, NAN);
    CEK(!c.out(ACT_BUZZER), "gangguan sensor belum bertahan 60 detik: buzzer tetap mati");
    c.update(68000, false, NAN, NAN);
    CEK(c.out(ACT_BUZZER), "gangguan sensor menetap 60 detik: buzzer berbunyi");
    c.update(69000, true, 21.0f, 78.0f);
    CEK(c.mode() == MODE_AUTO && !c.out(ACT_BUZZER), "sensor pulih: buzzer mati");
  }

  // 15) SAFE pilihan pengguna membungkam buzzer; MANUAL mengendalikan buzzer langsung
  {
    ControlLogic c = baru(0);
    c.update(40000, true, 41.0f, 59.0f);
    c.update(100000, true, 41.0f, 59.0f);
    CEK(c.out(ACT_BUZZER), "persiapan: buzzer bunyi");
    c.setMode(MODE_MANUAL);
    c.update(101000, true, 41.0f, 59.0f);
    CEK(!c.out(ACT_BUZZER), "masuk MANUAL: alarm otomatis langsung mati");

    c.setManual(ACT_BUZZER, true);
    c.update(102000, true, 41.0f, 59.0f);
    CEK(c.out(ACT_BUZZER), "MANUAL: buzzer bisa dinyalakan");
    c.setManual(ACT_BUZZER, false);
    c.update(103000, true, 41.0f, 59.0f);
    CEK(!c.out(ACT_BUZZER), "MANUAL: buzzer bisa dimatikan");

    ControlLogic safe = baru(0);
    safe.update(40000, true, 41.0f, 59.0f);
    safe.update(100000, true, 41.0f, 59.0f);
    CEK(safe.out(ACT_BUZZER), "SAFE: persiapan alarm bunyi");
    safe.setMode(MODE_SAFE);
    safe.update(101000, true, 41.0f, 59.0f);
    CEK(!safe.out(ACT_BUZZER), "SAFE pilihan pengguna: buzzer mati");

    ControlLogic m = baru(0);
    m.update(40000, true, 21.0f, 78.0f);
    m.setMode(MODE_MANUAL);
    m.setManual(ACT_BUZZER, true);
    m.update(41000, true, 21.0f, 78.0f);
    CEK(m.out(ACT_BUZZER), "MANUAL: buzzer menyala sesuai perintah");
    m.setManual(ACT_BUZZER, false);
    m.update(42000, true, 21.0f, 78.0f);
    CEK(!m.out(ACT_BUZZER), "MANUAL: buzzer mati sesuai perintah");
    m.update(43000, true, 30.0f, 78.0f);
    m.update(200000, true, 30.0f, 78.0f);
    CEK(!m.out(ACT_BUZZER), "MANUAL: tidak ada alarm otomatis");
  }

  // 16) Pemetaan pin sesuai wiring relay alat
  CEK(ACT_KOMPRESOR == 0 && ACT_BUZZER == 1 && ACT_FAN == 2 && ACT_MIST == 3,
      "urutan ID aktuator logis tidak berubah");
  CEK(PIN_RELAY_MIST == 25 && PIN_RELAY_FAN == 26 &&
          PIN_RELAY_BUZZER == 27 && PIN_RELAY_KOMPRESOR == 33,
      "K1 mist, K2 fan, K3 buzzer, K4 kompresor");

  // 17) Ganti Wi-Fi: berhasil hanya jika Wi-Fi DAN broker terjangkau
  {
    WifiSwitcher w(WifiSwitchSettings{20000, 30000});
    CEK(!w.sibuk(), "wifi: awalnya tidak sibuk");
    CEK(w.mulai(1000) && w.sibuk(), "wifi: mulai");
    CEK(!w.mulai(1500), "wifi: percobaan kedua ditolak saat sibuk");
    CEK(w.update(2000, false, false) == WFA_TIDAK_ADA, "wifi: menunggu");
    CEK(w.update(5000, true, false) == WFA_TIDAK_ADA && w.tahap() == WF_VERIFIKASI, "wifi: terhubung, menunggu broker");
    CEK(w.update(9000, true, true) == WFA_SIMPAN_BARU, "wifi: broker terjangkau -> simpan");
    CEK(w.hasil() == WFH_OK && !w.sibuk(), "wifi: hasil ok dan selesai");
  }
  {
    WifiSwitcher w(WifiSwitchSettings{20000, 30000});
    w.mulai(0);
    CEK(w.update(19999, false, false) == WFA_TIDAK_ADA, "wifi: belum lewat batas 20 detik");
    CEK(w.update(20000, false, false) == WFA_KEMBALI_LAMA, "wifi: tidak terhubung 20 detik -> kembali");
    CEK(w.hasil() == WFH_GAGAL_WIFI && !w.sibuk(), "wifi: hasil gagal_wifi");
    CEK(w.mulai(21000), "wifi: boleh mencoba lagi setelah gagal");
  }
  {
    WifiSwitcher w(WifiSwitchSettings{20000, 30000});
    w.mulai(0);
    w.update(4000, true, false);
    CEK(w.update(33999, true, false) == WFA_TIDAK_ADA, "wifi: broker masih ditunggu sebelum 30 detik");
    CEK(w.update(34000, true, false) == WFA_KEMBALI_LAMA, "wifi: broker tidak terjangkau 30 detik -> kembali");
    CEK(w.hasil() == WFH_GAGAL_BROKER, "wifi: hasil gagal_broker");
  }
  {
    WifiSwitcher w(WifiSwitchSettings{20000, 30000});
    w.mulai(0);
    w.update(4000, true, false);
    CEK(w.update(5000, false, false) == WFA_KEMBALI_LAMA, "wifi: putus saat verifikasi -> kembali ke jaringan lama");
    CEK(w.hasil() == WFH_GAGAL_WIFI, "wifi: putus saat verifikasi dilaporkan sebagai gagal_wifi");
  }
  {
    WifiSwitcher w(WifiSwitchSettings{20000, 30000});
    uint32_t t0 = 0xFFFFFF00u;  // millis() hampir meluap
    w.mulai(t0);
    CEK(w.update(t0 + 19000u, false, false) == WFA_TIDAK_ADA, "wifi: luapan millis, belum habis");
    CEK(w.update(t0 + 20000u, false, false) == WFA_KEMBALI_LAMA, "wifi: luapan millis, habis tepat waktu");
  }
  CEK(std::string(wifiHasilNama(WFH_OK)) == "ok" && std::string(wifiHasilNama(WFH_GAGAL_WIFI)) == "gagal_wifi" &&
      std::string(wifiHasilNama(WFH_GAGAL_BROKER)) == "gagal_broker" && std::string(wifiHasilNama(WFH_BELUM)) == "",
      "wifi: nama hasil sama dengan yang dibaca dashboard");

  // 18) Validasi isian
  CEK(wifiSsidValid("A") && wifiSsidValid("012345678901234567890123456789ab") && !wifiSsidValid("") &&
      !wifiSsidValid("012345678901234567890123456789abc") && !wifiSsidValid(nullptr), "ssid 1-32 byte");
  {
    std::string p63(63, 'a'), p64(64, 'a');
    CEK(wifiPassValid("") && wifiPassValid("12345678") && !wifiPassValid("1234567") &&
        wifiPassValid(p63.c_str()) && !wifiPassValid(p64.c_str()) && !wifiPassValid(nullptr),
        "password kosong atau 8-63 karakter");
  }
  CEK(wifiSsidAmanJson("Rumah Budi") && wifiSsidAmanJson("Kafe \xE2\x98\x95") && !wifiSsidAmanJson("\xFF\xFEx") &&
      !wifiSsidAmanJson("a\nb") && !wifiSsidAmanJson("\xC0\x80") && !wifiSsidAmanJson("\xE2\x98"), "ssid aman untuk JSON (UTF-8 valid)");

  // 19) Daftar jaringan hasil scan
  {
    Jaringan in[6] = {{"Rumah", -70, true}, {"", -30, true}, {"Kafe", -60, false}, {"Rumah", -45, true}, {"\xFF" "x", -20, true}, {"Kantor", -80, true}};
    Jaringan out[6];
    int n = wifiPilihJaringan(in, 6, out, 8);
    CEK(n == 3, "scan: kosong, SSID rusak dibuang, kembar digabung");
    CEK(std::string(out[0].ssid) == "Rumah" && out[0].rssi == -45, "scan: terkuat di atas, kembar memakai sinyal terkuat");
    CEK(std::string(out[1].ssid) == "Kafe" && std::string(out[2].ssid) == "Kantor", "scan: urut menurun");
    n = wifiPilihJaringan(in, 6, out, 2);
    CEK(n == 2, "scan: dibatasi maksimal");
    CEK(wifiPilihJaringan(in, 0, out, 8) == 0, "scan: daftar kosong");
  }

  // 20) Pembaruan kontrol tanpa pembacaan baru tidak boleh mengulang hitung gagal sensor
  {
    ControlLogic c = baru(0);
    c.update(2000, false, NAN, NAN, true);
    for (uint32_t t = 2010; t < 3000; t += 10) c.update(t, false, NAN, NAN, false);
    CEK(c.mode() == MODE_AUTO, "pembaruan kontrol berulang bukan kegagalan sensor baru");

    c.update(4000, false, NAN, NAN, true);
    c.update(6000, false, NAN, NAN, true);
    c.update(8000, false, NAN, NAN, true);
    for (uint32_t t = 8010; t < 9000; t += 10) c.update(t, false, NAN, NAN, false);
    CEK(c.mode() == MODE_AUTO, "SAFE belum aktif sebelum lima pembacaan sensor gagal");
    c.update(10000, false, NAN, NAN, true);
    CEK(c.mode() == MODE_SAFE, "SAFE aktif tepat setelah lima pembacaan baru gagal");
  }
  {
    ControlLogic c = baru(0);
    c.update(2000, true, 21.0f, 78.0f, true);
    c.setMode(MODE_MANUAL);
    c.setManual(ACT_FAN, true);
    c.update(2010, true, 21.0f, 78.0f, false);
    CEK(c.out(ACT_FAN), "perintah MANUAL diterapkan tanpa membaca ulang sensor");
  }

  std::printf("\nLulus: %d, Gagal: %d\n", lulus, gagal);
  return gagal == 0 ? 0 : 1;
}
