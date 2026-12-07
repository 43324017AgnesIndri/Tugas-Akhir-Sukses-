// sensor.h
// Membaca suhu dan kelembapan dari SHT31 (I2C, alamat 0x44 atau 0x45).
// Library (Library Manager): "Adafruit SHT31 Library"

#pragma once
#include <Wire.h>
#include <Adafruit_SHT31.h>
#include <math.h>
#include "config.h"

static Adafruit_SHT31 sht31;
static uint8_t sensorAddress = 0;

// Mengembalikan true jika sensor ditemukan.
inline bool sensorBegin() {
  Wire.begin(PIN_SDA, PIN_SCL);

  sensorAddress = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("[I2C] perangkat ditemukan pada alamat 0x%02X\n", addr);
      if (addr == 0x44 || addr == 0x45) sensorAddress = addr;
    }
  }

  if (sensorAddress == 0) return false;
  if (!sht31.begin(sensorAddress)) return false;
  sht31.heater(false);
  Serial.printf("[SENSOR] SHT31 terdeteksi pada alamat 0x%02X\n", sensorAddress);
  return true;
}

// Membaca sensor. Mengembalikan false jika gagal atau nilainya tidak masuk akal.
inline bool sensorRead(float &suhu, float &lembap) {
  float t = sht31.readTemperature();
  float h = sht31.readHumidity();
  if (!isfinite(t) || !isfinite(h)) {
    Serial.printf("[SENSOR] pembacaan tidak valid: suhu=%.2f kelembapan=%.2f\n", t, h);
    return false;
  }
  if (t < -40.0f || t > 125.0f || h < 0.0f || h > 100.0f) {
    Serial.printf("[SENSOR] nilai diluar batas: suhu=%.2f kelembapan=%.2f\n", t, h);
    return false;
  }

  suhu = t;
  lembap = h;
  return true;
}
