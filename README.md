# 🔥 ESP32 Alarm Kebakaran (Fire Alarm System)

Sistem alarm kebakaran berbasis **ESP32** yang terintegrasi dengan **Telegram Bot** dan **Thinger.io** via MQTT. Sistem ini mendeteksi gas/asap menggunakan sensor **MQ2** dan **MQ7**, lalu mengirimkan notifikasi otomatis ke Telegram serta menampilkan data secara real-time di Thinger.io dashboard.

---

## 📋 Fitur Utama

- 🔍 **Deteksi Gas & Asap** menggunakan sensor MQ2 (LPG, asap) dan MQ7 (gas CO)
- 🔔 **Alarm Aktif** dengan buzzer dan LED indikator
- 📱 **Notifikasi Telegram** otomatis saat bahaya terdeteksi
- 🤖 **Bot Telegram** dengan perintah interaktif (status, alarm on/off, reset)
- 📡 **Kirim Data ke Thinger.io** via protokol MQTT setiap 5 detik
- 🔒 **Whitelist Chat ID** agar hanya pengguna tertentu yang bisa mengakses bot

---

## 🛠️ Komponen Hardware

| Komponen         | Jumlah | Keterangan                         |
|------------------|--------|------------------------------------|
| ESP32            | 1      | Mikrokontroler utama               |
| Sensor MQ2       | 1      | Deteksi asap, LPG, H2              |
| Sensor MQ7       | 1      | Deteksi gas CO (karbon monoksida)  |
| Buzzer Active    | 1      | Alarm suara                        |
| LED              | 1      | Indikator bahaya                   |
| Resistor 220Ω    | 1      | Untuk LED                          |
| Kabel Jumper     | -      | Penghubung komponen                |
| Breadboard       | 1      | (opsional)                         |

---

## 📌 Konfigurasi Pin ESP32

| Komponen   | Pin ESP32 | Mode   |
|------------|-----------|--------|
| MQ2 AO     | 34        | INPUT  |
| MQ2 DO     | 32        | INPUT  |
| MQ7 AO     | 35        | INPUT  |
| MQ7 DO     | 33        | INPUT  |
| Buzzer     | 27        | OUTPUT |
| LED        | 26        | OUTPUT |

---

## 📦 Library yang Dibutuhkan

Install melalui **Arduino Library Manager**:

| Library               | Author           |
|-----------------------|------------------|
| `UniversalTelegramBot`| Brian Lough      |
| `ArduinoJson`         | Benoit Blanchon  |
| `PubSubClient`        | Nick O'Leary     |
| `WiFi` & `WiFiClientSecure` | Built-in ESP32 |

---

## ⚙️ Konfigurasi Program

Sebelum upload, sesuaikan konfigurasi berikut di file `kebakaran_esp32.ino`:

### WiFi
```cpp
const char* ssid     = "nama_wifi_kamu";
const char* password = "password_wifi_kamu";
```

### Telegram Bot
```cpp
#define BOT_TOKEN "TOKEN_BOT_TELEGRAM_KAMU"

String chatIDs[] = {
  "CHAT_ID_1",
  "CHAT_ID_2"
};
int jumlahChatID = 2;
```

> 💡 Cara mendapatkan **BOT TOKEN**: hubungi [@BotFather](https://t.me/BotFather) di Telegram.  
> 💡 Cara mendapatkan **Chat ID**: kirim pesan ke bot lalu cek di `https://api.telegram.org/bot<TOKEN>/getUpdates`

### MQTT Thinger.io
```cpp
const char* mqtt_server   = "backend.thinger.io";
const int   mqtt_port     = 1883;
const char* mqtt_user     = "username_thinger_kamu";
const char* mqtt_client_id = "nama_device_kamu";
const char* mqtt_password  = "mqtt_password_kamu";
const char* mqtt_topic     = "telemetry";
```

---

## 🤖 Perintah Bot Telegram

| Perintah     | Fungsi                                        |
|--------------|-----------------------------------------------|
| `/start`     | Menampilkan menu dan daftar perintah          |
| `/status`    | Menampilkan nilai sensor MQ2, MQ7, dan kondisi alarm |
| `/alarm_on`  | Menyalakan alarm secara manual                |
| `/alarm_off` | Mematikan alarm manual                        |
| `/reset`     | Reset flag notifikasi bahaya                  |

---

## 📡 Format Data MQTT (JSON)

Data yang dikirim ke Thinger.io setiap 5 detik:

```json
{
  "mq2_ao": 512,
  "mq2_do": 1,
  "mq7_ao": 300,
  "mq7_do": 1,
  "mq2_bahaya": false,
  "mq7_bahaya": false,
  "alarm_bahaya": false,
  "alarm_manual": false,
  "led": 0
}
```

---

## 🔧 Cara Kerja Sistem

```
Sensor MQ2 / MQ7
      │
      ▼
  Baca DO (Digital Output)
  DO = LOW  → Gas/Asap TERDETEKSI ⚠️
  DO = HIGH → Kondisi AMAN ✅
      │
      ├── BAHAYA → Bunyikan Buzzer + Nyalakan LED
      │         → Kirim notifikasi Telegram (1x)
      │
      └── AMAN  → Matikan Buzzer + LED
                → Reset flag notifikasi

Setiap 5 detik → Kirim data JSON ke Thinger.io via MQTT
Setiap 2 detik → Cek pesan/perintah dari Telegram Bot
```

---

## 💡 Catatan Penting

### Buzzer Passive vs Active

**Active Buzzer** (default program ini):
```cpp
void bunyikanAlarm() {
  digitalWrite(BUZZER_PIN, HIGH);
  delay(300);
  digitalWrite(BUZZER_PIN, LOW);
  delay(300);
}
```

**Passive Buzzer** (ganti dengan ini jika buzzer tidak bunyi):
```cpp
void bunyikanAlarm() {
  tone(BUZZER_PIN, 1000);
  delay(300);
  noTone(BUZZER_PIN);
  delay(300);
}
```

### Logika DO Sensor MQ Terbalik

Jika alarm berbunyi padahal tidak ada gas (atau sebaliknya), ubah:
```cpp
// Semula
mq2Bahaya = (mq2DO == LOW);

// Ganti menjadi
mq2Bahaya = (mq2DO == HIGH);
```

### Gunakan AO + DO Bersamaan

Aktifkan komentar berikut untuk deteksi lebih sensitif menggunakan AO:
```cpp
mq2Bahaya = (mq2DO == LOW) || (mq2AO > batasMQ2);
mq7Bahaya = (mq7DO == LOW) || (mq7AO > batasMQ7);
```

---

## 🗂️ Struktur Project

```
kebakaran_esp32/
│
├── kebakaran_esp32.ino   # File program utama Arduino
└── README.md             # Dokumentasi project
```

---

## 👤 Author

**Muchibzainul**  
Project: ESP32 Fire & Gas Alarm System dengan Telegram & Thinger.io MQTT

---

## 📄 Lisensi

Project ini bersifat open-source dan bebas digunakan untuk keperluan edukasi dan pengembangan.
