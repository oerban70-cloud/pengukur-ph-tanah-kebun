// PengukurPhTanahKebun — Pengukur pH tanah kebun (ESP32 + sensor pH tanah
// analog + LCD I2C)
// ---------------------------------------------------------------------------
// Probe pH tanah ditusukkan ke tanah kebun. Modul pemancar (transmitter)
// probe mengubah keasaman tanah menjadi tegangan analog 0-5 V yang
// linier terhadap pH 0-14. Karena ADC ESP32 hanya sampai 3,3 V, tegangan
// itu diturunkan dulu lewat pembagi tegangan 18k + 33k (rasio 0,647),
// lalu dibaca ESP32 lewat ADC, dirata-rata 10 sampel, dan dikonversi
// jadi angka pH dengan kalibrasi dua titik. Hasilnya tampil di LCD 16x2
// I2C tiap detik.
//
// pH ideal tanah kebun: 6,0 sampai 7,0 (kebanyakan sayur tumbuh subur di
// rentang ini). Di bawah 6,0 tanah terlalu asam — perlu kapur dolomit.
// Di atas 7,0 tanah terlalu basa — perlu kompos atau belerang. Di luar
// rentang ideal, buzzer berbunyi dan LED merah menyala, LED hijau padam.
// Di dalam rentang ideal, LED hijau menyala dan buzzer diam.
//
// Kalibrasi (lakukan sekali dengan larutan buffer pH 7 dan pH 4):
//   1. Celup probe ke buffer pH 7, catat tegangan modul dari Serial
//      Monitor. Isi nilai itu ke PH_TEGANGAN_NETRAL.
//   2. Celup probe ke buffer pH 4, hitung kemiringan:
//      PH_VOLT_PER_UNIT = (tegangan pH 7 - tegangan pH 4) / 3.
//      Nilai awal 0,36 V per satuan pH (5 V / 14 satuan pH) sudah cukup
//      untuk pemakaian kebun.
//
// Catatan pembagi tegangan: tegangan modul maksimum 5 V (pH 14) menjadi
// 3,24 V di ADC setelah pembagi 18k + 33k — masih di bawah 3,3 V, jadi
// seluruh rentang pH 0-14 terbaca tanpa jenuh.
//
// Wiring (lihat schematic.png):
//   Modul pH tanah  AO  -> pembagi tegangan 18k + 33k -> GPIO34 (ADC1)
//   Modul pH tanah  VCC -> 5V (VIN), GND -> GND
//   LCD 16x2 I2C (0x27) SDA -> GPIO21, SCL -> GPIO22, VCC -> 5V, GND -> GND
//   Buzzer aktif HIGH   +  -> GPIO25, - -> GND
//   LED merah (seri resistor 220 ohm)  anoda -> GPIO33, katoda -> GND
//   LED hijau (seri resistor 220 ohm)  anoda -> GPIO32, katoda -> GND
//   ESP32 dicatu USB 5V.
//
// Library yang dipakai:
//   LiquidCrystal_I2C 1.1.2 (lihat folder libraries/)
// ---------------------------------------------------------------------------

#include <LiquidCrystal_I2C.h>
#include <Wire.h>

// ------------------------- Konfigurasi -------------------------------------
// Pin sensor dan aktuator.
constexpr uint8_t PIN_PH_ANALOG = 34;  // AO modul pH tanah, lewat pembagi
constexpr uint8_t PIN_BUZZER    = 25;  // buzzer aktif HIGH
constexpr uint8_t PIN_LED_MERAH = 33;  // LED merah alarm, aktif HIGH
constexpr uint8_t PIN_LED_HIJAU = 32;  // LED hijau normal, aktif HIGH

// Pin I2C LCD (pin default Wire ESP32).
constexpr uint8_t PIN_LCD_SDA = 21;
constexpr uint8_t PIN_LCD_SCL = 22;

// Alamat dan ukuran LCD.
constexpr uint8_t LCD_ALAMAT = 0x27;
constexpr uint8_t LCD_KOLOM  = 16;
constexpr uint8_t LCD_BARIS  = 2;

// ADC ESP32: resolusi 12 bit, referensi 3,3 V.
constexpr uint16_t ADC_MAKS        = 4095;
constexpr float    ADC_TEGANGAN_REF = 3.3f;

// Pembagi tegangan 18k (atas) + 33k (bawah): rasio = 33 / (18 + 33).
constexpr float PEMBAGI_RASIO = 33.0f / (18.0f + 33.0f);

// Kalibrasi pH (lihat cara kalibrasi di header).
constexpr float PH_TEGANGAN_NETRAL = 2.50f;  // tegangan modul saat pH 7
constexpr float PH_VOLT_PER_UNIT   = 0.36f;  // volt per satuan pH (5 V / 14)

// Rentang pH ideal tanah kebun.
constexpr float PH_MIN_IDEAL = 6.0f;
constexpr float PH_MAX_IDEAL = 7.0f;

// Sampling dan interval ukur.
constexpr uint8_t  JUMLAH_SAMPEL    = 10;    // sampel yang dirata-rata
constexpr uint32_t JEDA_SAMPEL_MS   = 20;    // jeda antar sampel
constexpr uint32_t INTERVAL_UKUR_MS = 1000;  // ukur dan tampil tiap 1 detik
constexpr uint32_t BAUD_SERIAL      = 115200;

// ------------------------- Objek global ------------------------------------
LiquidCrystal_I2C lcd(LCD_ALAMAT, LCD_KOLOM, LCD_BARIS);

uint32_t waktuUkurTerakhir = 0;  // millis() pengukuran terakhir

// ------------------------- Fungsi ------------------------------------------
// Baca tegangan keluaran modul pH tanah (volt), rata-rata dari beberapa
// sampel supaya angka di LCD tidak lompat-lompat. Nilai ADC dikembalikan
// ke tegangan modul dengan membagi rasio pembagi tegangan.
float bacaTeganganPh() {
  uint32_t jumlah = 0;
  for (uint8_t i = 0; i < JUMLAH_SAMPEL; i++) {
    jumlah += analogRead(PIN_PH_ANALOG);
    delay(JEDA_SAMPEL_MS);
  }
  float rataRata = jumlah / static_cast<float>(JUMLAH_SAMPEL);
  float teganganAdc = rataRata * ADC_TEGANGAN_REF / ADC_MAKS;
  return teganganAdc / PEMBAGI_RASIO;
}

// Ubah tegangan modul (volt) menjadi angka pH memakai kalibrasi dua titik:
// pH 7 pada PH_TEGANGAN_NETRAL, tiap satuan pH geser PH_VOLT_PER_UNIT.
// Tanah asam menaikkan tegangan, tanah basa menurunkannya.
float teganganKePh(float tegangan) {
  return 7.0f + (PH_TEGANGAN_NETRAL - tegangan) / PH_VOLT_PER_UNIT;
}

// Teks status berdasarkan rentang ideal tanah kebun.
// Saran perbaikannya (kapur dolomit / kompos) tampil di Serial Monitor.
const char* statusPh(float ph) {
  if (ph < PH_MIN_IDEAL) {
    return "ASAM";
  }
  if (ph > PH_MAX_IDEAL) {
    return "BASA";
  }
  return "IDEAL";
}

// Tampilkan pH dan status di LCD (baris 1 angka, baris 2 status).
void tampilkanLcd(float ph, const char* status) {
  lcd.setCursor(0, 0);
  lcd.print("pH tanah: ");
  lcd.print(ph, 2);
  lcd.print("   ");
  lcd.setCursor(0, 1);
  lcd.print("Status: ");
  lcd.print(status);
  lcd.print("     ");
}

// Atur buzzer dan LED sesuai kondisi alarm (true = di luar rentang ideal).
void aturAlarm(bool alarm) {
  digitalWrite(PIN_BUZZER, alarm ? HIGH : LOW);
  digitalWrite(PIN_LED_MERAH, alarm ? HIGH : LOW);
  digitalWrite(PIN_LED_HIJAU, alarm ? LOW : HIGH);
}

void setup() {
  Serial.begin(BAUD_SERIAL);
  Serial.println("Pengukur pH tanah kebun mulai...");

  pinMode(PIN_PH_ANALOG, INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  aturAlarm(false);

  Wire.begin(PIN_LCD_SDA, PIN_LCD_SCL);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Pengukur pH tanah");
  lcd.setCursor(0, 1);
  lcd.print("ESP32 + probe pH");
  delay(2000);
  lcd.clear();
}

void loop() {
  uint32_t sekarang = millis();
  if (sekarang - waktuUkurTerakhir < INTERVAL_UKUR_MS) {
    return;
  }
  waktuUkurTerakhir = sekarang;

  float tegangan = bacaTeganganPh();
  float ph = teganganKePh(tegangan);
  const char* status = statusPh(ph);
  bool alarm = (ph < PH_MIN_IDEAL) || (ph > PH_MAX_IDEAL);

  tampilkanLcd(ph, status);
  aturAlarm(alarm);

  Serial.print("Tegangan modul: ");
  Serial.print(tegangan, 3);
  Serial.print(" V  pH: ");
  Serial.print(ph, 2);
  Serial.print("  Status: ");
  Serial.print(status);
  if (ph < PH_MIN_IDEAL) {
    Serial.println("  (tambah kapur dolomit)");
  } else if (ph > PH_MAX_IDEAL) {
    Serial.println("  (tambah kompos/belerang)");
  } else {
    Serial.println("  (tanah ideal)");
  }
}
