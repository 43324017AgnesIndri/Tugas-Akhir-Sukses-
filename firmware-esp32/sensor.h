// sensor.h
// Membaca suhu dan kelembapan dari SHT40 (I2C, alamat 0x44).
// Library (Library Manager): "Adafruit SHT4x Library"

#pragma once
#include <Wire.h>
#include <Adafruit_SHT4x.h>
#include <math.h>
#include "config.h"

static Adafruit_SHT4x sht40;

// Mengembalikan true jika sensor ditemukan.
inline bool sensorBegin() {
  Wire.begin(PIN_SDA, PIN_SCL);
  if (!sht40.begin(&Wire)) return false;
  sht40.setPrecision(SHT4X_HIGH_PRECISION);
  sht40.setHeater(SHT4X_NO_HEATER);
  return true;
}

// Membaca sensor. Mengembalikan false jika gagal atau nilainya tidak masuk akal.
inline bool sensorRead(float &suhu, float &lembap) {
  sensors_event_t humidityEvent, temperatureEvent;
  if (!sht40.getEvent(&humidityEvent, &temperatureEvent)) return false;

  float t = temperatureEvent.temperature;
  float h = humidityEvent.relative_humidity;
  if (!isfinite(t) || !isfinite(h)) return false;
  if (t < -40.0f || t > 125.0f) return false;

  // Batasi pembacaan kelembapan yang sedikit di luar rentang.
  if (h < 0.0f) h = 0.0f;
  if (h > 100.0f) h = 100.0f;

  suhu = t;
  lembap = h;
  return true;
}
