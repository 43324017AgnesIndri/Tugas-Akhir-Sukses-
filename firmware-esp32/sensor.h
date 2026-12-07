// sensor.h
// Membaca suhu dan kelembapan dari SHT31 (I2C, alamat 0x44).
// Library (Library Manager): "Adafruit SHT31 Library"

#pragma once
#include <Wire.h>
#include <Adafruit_SHT31.h>
#include <math.h>
#include "config.h"

static Adafruit_SHT31 sht31;

// Mengembalikan true jika sensor ditemukan.
inline bool sensorBegin() {
  Wire.begin(PIN_SDA, PIN_SCL);
if (!sht31.begin(0x44)) return false;

  
  if (!sht31.begin()) return false;
  sht31.heater(false);
  return true;
}

// Membaca sensor. Mengembalikan false jika gagal atau nilainya tidak masuk akal.
inline bool sensorRead(float &suhu, float &lembap) {
  float t = sht31.readTemperature();
  float h = sht31.readHumidity();
  if (isnan(t) || isnan(h)) return false;
  if (t < -40.0f || t > 125.0f) return false;

  // SHT31 kadang melaporkan sedikit di atas 100 % atau di bawah 0 %
  if (h < 0.0f) h = 0.0f;
  if (h > 100.0f) h = 100.0f;
 

  suhu = t;
  lembap = h;
  return true;
}
