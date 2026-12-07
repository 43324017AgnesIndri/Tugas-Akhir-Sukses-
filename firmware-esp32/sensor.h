// sensor.h
// Membaca suhu dan kelembapan dari DHT22 pada pin DATA digital.
// Library (Library Manager): "DHT sensor library" by Adafruit.

#pragma once
#include <DHT.h>
#include <math.h>
#include "config.h"

static DHT dht22(PIN_DHT22, DHT22);

inline void sensorBegin() {
  dht22.begin();
}

// Membaca sensor. Mengembalikan false jika gagal atau nilainya tidak masuk akal.
inline bool sensorRead(float &suhu, float &lembap) {
  float t = dht22.readTemperature();
  float h = dht22.readHumidity();
  if (!isfinite(t) || !isfinite(h)) return false;
  if (t < -40.0f || t > 80.0f) return false;
  if (h < 0.0f || h > 100.0f) return false;

  suhu = t;
  lembap = h;
  return true;
}
