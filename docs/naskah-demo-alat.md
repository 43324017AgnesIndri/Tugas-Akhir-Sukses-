# Naskah Singkat Demo Alat

## Bahasa Indonesia

“Alat ini menggunakan power supply untuk menyediakan daya ke dua terminal
block, yaitu terminal block DC dan terminal block AC, melalui keluaran yang
sesuai. Terminal block DC menyuplai fan dan board mist maker. Terminal block AC
menyuplai buzzer, kompresor, dan beban AC lainnya.”

“DHT22 membaca suhu dan kelembapan, lalu mengirimkan datanya ke ESP32. ESP32
memproses data dan mengendalikan aktuator melalui modul relay empat kanal.
Fan, mist maker, buzzer, dan kompresor bekerja sesuai mode serta kondisi yang
ditentukan. LCD I2C menampilkan informasi suhu, kelembapan, dan status alat.”

“Dengan demikian, power supply dan terminal block menyalurkan daya, DHT22
membaca kondisi lingkungan, ESP32 mengatur kerja sistem, relay mengendalikan
aktuator, dan LCD menampilkan informasi.”

## English

“This device uses a power supply to provide power to two terminal blocks: a DC
terminal block and an AC terminal block, through their corresponding outputs.
The DC terminal block supplies the fan and mist-maker board. The AC terminal
block supplies the buzzer, compressor, and other AC loads.”

“The DHT22 measures temperature and humidity and sends the readings to the
ESP32. The ESP32 processes the readings and controls the actuators through a
four-channel relay module. The fan, mist maker, buzzer, and compressor operate
according to the selected mode and system conditions. The I2C LCD displays the
temperature, humidity, and device status.”

“In summary, the power supply and terminal blocks distribute power, the DHT22
measures the environment, the ESP32 controls the system, the relays switch the
actuators, and the LCD displays the information.”

## Catatan keselamatan

Pastikan keluaran AC dan DC, tegangan, serta rating setiap komponen sesuai
dengan label dan spesifikasi power supply. Terminal AC harus tertutup dan
terisolasi; jangan menyentuh kabel atau terminal saat alat diberi daya.
