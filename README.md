# Pengukur pH Tanah Kebun — ESP32 + Sensor pH Tanah + LCD I2C

Sayur di kebunmu kerdil terus padahal sudah disiram tiap hari? Sebelum
tambah pupuk, cek dulu pH tanahnya. Alat kecil ini menusukkan probe pH ke
tanah kebun dan menampilkan angka pH-nya di LCD — kalau pH di luar rentang
ideal, buzzer berbunyi dan LED merah menyala.

> 🎥 **Video demo (YouTube Shorts):** https://www.youtube.com/shorts/9TJ5WrolaQA

## Cara kerja

Probe pH tanah mengubah keasaman tanah menjadi tegangan analog 0–5 V
yang linier terhadap pH 0–14 (pH 7 pada 2,50 V, tiap satuan pH menggeser
0,36 V). Karena ADC ESP32 hanya sampai 3,3 V, tegangan itu diturunkan
dulu lewat pembagi tegangan 18k + 33k (rasio 0,647) sehingga 5 V modul
menjadi 3,24 V di ADC — seluruh rentang pH 0–14 terbaca tanpa jenuh.

ESP32 membaca tegangan lewat ADC 12-bit, merata-rata 10 sampel supaya
angka stabil, mengonversinya jadi angka pH dengan kalibrasi dua titik
(buffer pH 7 dan pH 4), lalu menampilkannya di LCD 16x2 I2C tiap detik.

pH ideal tanah kebun adalah **6,0–7,0** (kebanyakan sayur tumbuh subur
di rentang ini). Di bawah 6,0 tanah terlalu asam — tambah kapur dolomit.
Di atas 7,0 tanah terlalu basa — tambah kompos atau belerang. Di luar
rentang ideal, buzzer berbunyi dan LED merah menyala; di dalam rentang
ideal, LED hijau menyala.

## Wiring

| Komponen | Pin modul | ESP32 / lain |
|---|---|---|
| Modul pH tanah | AO | GPIO34 (ADC1, lewat pembagi 18k + 33k) |
| Modul pH tanah | VCC | 5V (VIN) |
| Modul pH tanah | GND | GND |
| LCD 16x2 I2C (0x27) | SDA | GPIO21 |
| LCD 16x2 I2C (0x27) | SCL | GPIO22 |
| LCD 16x2 I2C (0x27) | VCC | 5V (VIN) |
| LCD 16x2 I2C (0x27) | GND | GND |
| Buzzer aktif HIGH | + | GPIO25 |
| Buzzer aktif HIGH | − | GND |
| LED merah + resistor 220 Ω | anoda | GPIO33 |
| LED merah | katoda | GND |
| LED hijau + resistor 220 Ω | anoda | GPIO32 |
| LED hijau | katoda | GND |
| Pembagi tegangan | 18k (seri) + 33k (ke GND) | antara AO modul dan GPIO34 |
| ESP32 | USB | Adaptor USB 5V |

Skema lengkap: [`schematic.png`](schematic.png)

## Konfigurasi

Semua pengaturan ada di bagian atas sketch
[`PengukurPhTanahKebun/PengukurPhTanahKebun.ino`](PengukurPhTanahKebun/PengukurPhTanahKebun.ino):

- `PH_TEGANGAN_NETRAL = 2,50 V` — tegangan modul saat pH 7
- `PH_VOLT_PER_UNIT = 0,36 V` — volt per satuan pH (5 V / 14)
- `PH_MIN_IDEAL = 6,0` dan `PH_MAX_IDEAL = 7,0` — rentang ideal kebun
- `JUMLAH_SAMPEL = 10`, `INTERVAL_UKUR_MS = 1000` — rata-rata dan
  interval tampil di LCD

### Kalibrasi dua titik (lakukan sekali)

1. Celup probe ke larutan buffer pH 7, catat tegangan modul dari Serial
   Monitor, isi ke `PH_TEGANGAN_NETRAL`.
2. Celup probe ke buffer pH 4, hitung
   `PH_VOLT_PER_UNIT = (tegangan pH 7 − tegangan pH 4) / 3`.

## Komponen

- ESP32 DevKit
- Modul sensor pH tanah analog (probe + transmitter, output 0–5 V)
- LCD 16x2 I2C (alamat 0x27)
- Buzzer aktif HIGH
- LED merah + LED hijau + resistor 220 Ω (2 buah)
- Resistor 18k + 33k (pembagi tegangan)
- Adaptor USB 5V

## Hasil compile (terverifikasi)

- Board: ESP32 DevKit (`esp32:esp32:esp32`), Arduino-CLI 1.6.0,
  ESP32 core 4.0.0
- Sketch memakai **322.549 byte (24%)** dari program storage
  (maksimum 1.310.720 byte)
- Variabel global memakai **24.704 byte (7%)** dari dynamic memory
  (maksimum 327.680 byte)
- Library: LiquidCrystal_I2C 1.1.2 (lihat folder `libraries/`)

## Lisensi

MIT — lihat [`LICENSE`](LICENSE).
