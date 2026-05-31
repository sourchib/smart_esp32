#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>

// ================= WIFI =================
const char* ssid = "bismillah";
const char* password = "bismillah";

// ================= TELEGRAM =================
#define BOT_TOKEN "8717102030:AAE8DYVMEPpw9B2UFn4nIItQG6fDE9xLFT0"

// Daftar CHAT ID Telegram yang boleh akses bot
String chatIDs[] = {
  "8216812972",
  "6286211138"
};

int jumlahChatID = 2;

WiFiClientSecure secured_client;
UniversalTelegramBot bot(BOT_TOKEN, secured_client);

const char* mqtt_server = "backend.thinger.io";
const int mqtt_port = 1883;

const char* mqtt_user = "muchibzainul";
const char* mqtt_client_id = "esp32_alarm_kebakaran";
const char* mqtt_password = "iOolHAo%19UG-%4X";

const char* mqtt_topic = "telemetry";

WiFiClient espClient;
PubSubClient mqttClient(espClient);

// ================= PIN SENSOR =================
#define MQ2_AO 34
#define MQ2_DO 32

#define MQ7_AO 35
#define MQ7_DO 33

#define BUZZER_PIN 27
#define LED_PIN 26

// ================= BATAS SENSOR ANALOG =================
// Alarm utama pakai DO. AO tetap dikirim ke Telegram dan Thinger.io.
int batasMQ2 = 4000;
int batasMQ7 = 4000;

// ================= VARIABLE =================
unsigned long lastTelegramCheck = 0;
const unsigned long telegramInterval = 2000;

unsigned long lastMqttPublish = 0;
const unsigned long mqttPublishInterval = 5000;

bool alarmManual = false;
bool notifikasiTerkirim = false;

int mq2AO = 0;
int mq7AO = 0;
int mq2DO = 0;
int mq7DO = 0;

bool mq2Bahaya = false;
bool mq7Bahaya = false;
bool alarmBahaya = false;

// ================= CEK AKSES TELEGRAM =================
bool cekAkses(String chat_id) {
  for (int i = 0; i < jumlahChatID; i++) {
    if (chat_id == chatIDs[i]) {
      return true;
    }
  }
  return false;
}

// ================= FUNGSI ALARM =================
// Untuk active buzzer
void bunyikanAlarm() {
  digitalWrite(LED_PIN, HIGH);

  digitalWrite(BUZZER_PIN, HIGH);
  delay(300);

  digitalWrite(BUZZER_PIN, LOW);
  delay(300);
}

void matikanAlarm() {
  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);
}

/*
Jika buzzer kamu passive dan tidak bunyi, ganti fungsi bunyikanAlarm()
dan matikanAlarm() di atas dengan versi ini:

void bunyikanAlarm() {
  digitalWrite(LED_PIN, HIGH);

  tone(BUZZER_PIN, 1000);
  delay(300);

  noTone(BUZZER_PIN);
  delay(300);
}

void matikanAlarm() {
  digitalWrite(LED_PIN, LOW);
  noTone(BUZZER_PIN);
}
*/

// ================= FUNGSI TELEGRAM =================
void kirimTelegram(String pesan) {
  for (int i = 0; i < jumlahChatID; i++) {
    bot.sendMessage(chatIDs[i], pesan, "");
    delay(500);
  }
}

void handleTelegramMessage(int jumlahPesan) {
  for (int i = 0; i < jumlahPesan; i++) {
    String chat_id = bot.messages[i].chat_id;
    String text = bot.messages[i].text;

    Serial.print("Chat ID masuk: ");
    Serial.println(chat_id);
    Serial.print("Pesan masuk: ");
    Serial.println(text);

    if (!cekAkses(chat_id)) {
      bot.sendMessage(chat_id, "Akses ditolak. Chat ID kamu: " + chat_id, "");
      continue;
    }

    if (text == "/start") {
      String pesan = "Bot Alarm Kebakaran ESP32 aktif.\n\n";
      pesan += "Perintah:\n";
      pesan += "/status - Cek sensor MQ2 dan MQ7\n";
      pesan += "/alarm_on - Nyalakan alarm manual\n";
      pesan += "/alarm_off - Matikan alarm manual\n";
      pesan += "/reset - Reset notifikasi alarm\n";

      bot.sendMessage(chat_id, pesan, "");
    }

    else if (text == "/status") {
      String status = "Status Sensor ESP32\n\n";
      status += "MQ2 AO: " + String(mq2AO) + "\n";
      status += "MQ2 DO: " + String(mq2DO) + "\n";
      status += "MQ7 AO: " + String(mq7AO) + "\n";
      status += "MQ7 DO: " + String(mq7DO) + "\n\n";

      if (alarmBahaya) {
        status += "Kondisi: BAHAYA GAS/API\n";
      } else {
        status += "Kondisi: AMAN\n";
      }

      status += "Alarm manual: ";
      status += alarmManual ? "ON" : "OFF";

      bot.sendMessage(chat_id, status, "");
    }

    else if (text == "/alarm_on") {
      alarmManual = true;
      bot.sendMessage(chat_id, "Alarm manual dinyalakan.", "");
    }

    else if (text == "/alarm_off") {
      alarmManual = false;
      matikanAlarm();
      bot.sendMessage(chat_id, "Alarm manual dimatikan.", "");
    }

    else if (text == "/reset") {
      notifikasiTerkirim = false;
      bot.sendMessage(chat_id, "Notifikasi alarm sudah di-reset.", "");
    }

    else {
      bot.sendMessage(chat_id, "Perintah tidak dikenal. Ketik /start", "");
    }
  }
}

// ================= FUNGSI WIFI =================
void koneksiWiFi() {
  Serial.println("Menghubungkan ke WiFi...");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi terhubung");
  Serial.print("IP ESP32: ");
  Serial.println(WiFi.localIP());
}

// ================= FUNGSI MQTT =================
void reconnectMQTT() {
  while (!mqttClient.connected()) {
    Serial.print("Menghubungkan ke MQTT Thinger.io... ");

    bool connected = mqttClient.connect(
      mqtt_client_id,
      mqtt_user,
      mqtt_password
    );

    if (connected) {
      Serial.println("BERHASIL");
    } else {
      Serial.print("GAGAL, rc=");
      Serial.print(mqttClient.state());
      Serial.println(" coba lagi 5 detik");
      delay(5000);
    }
  }
}

void kirimDataMQTT() {
  StaticJsonDocument<256> doc;

  doc["mq2_ao"] = mq2AO;
  doc["mq2_do"] = mq2DO;
  doc["mq7_ao"] = mq7AO;
  doc["mq7_do"] = mq7DO;
  doc["mq2_bahaya"] = mq2Bahaya;
  doc["mq7_bahaya"] = mq7Bahaya;
  doc["alarm_bahaya"] = alarmBahaya;
  doc["alarm_manual"] = alarmManual;
  doc["led"] = digitalRead(LED_PIN);

  char payload[256];
  serializeJson(doc, payload);

  bool sukses = mqttClient.publish(mqtt_topic, payload);

  Serial.print("Publish MQTT: ");
  Serial.println(payload);

  if (sukses) {
    Serial.println("Data berhasil dikirim ke Thinger.io");
  } else {
    Serial.println("Data gagal dikirim ke Thinger.io");
  }
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  pinMode(MQ2_AO, INPUT);
  pinMode(MQ2_DO, INPUT);

  pinMode(MQ7_AO, INPUT);
  pinMode(MQ7_DO, INPUT);

  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  matikanAlarm();

  koneksiWiFi();

  secured_client.setInsecure();

  mqttClient.setServer(mqtt_server, mqtt_port);

  reconnectMQTT();

  kirimTelegram("ESP32 Alarm Kebakaran aktif. Telegram dan Thinger.io MQTT terhubung.");
}

// ================= LOOP =================
void loop() {
  if (!mqttClient.connected()) {
    reconnectMQTT();
  }

  mqttClient.loop();

  // Baca sensor
  mq2AO = analogRead(MQ2_AO);
  mq7AO = analogRead(MQ7_AO);

  mq2DO = digitalRead(MQ2_DO);
  mq7DO = digitalRead(MQ7_DO);

  /*
    Umumnya modul MQ:
    DO = LOW  berarti gas/asap terdeteksi
    DO = HIGH berarti aman

    Jika alarm terbalik, ubah LOW menjadi HIGH.
  */

  // Alarm utama pakai DO
  mq2Bahaya = (mq2DO == LOW);
  mq7Bahaya = (mq7DO == LOW);

  // Kalau ingin AO juga ikut mendeteksi, aktifkan 2 baris ini:
  // mq2Bahaya = (mq2DO == LOW) || (mq2AO > batasMQ2);
  // mq7Bahaya = (mq7DO == LOW) || (mq7AO > batasMQ7);

  alarmBahaya = mq2Bahaya || mq7Bahaya;

  bool alarmAktif = alarmBahaya || alarmManual;

  Serial.print("MQ2 AO: ");
  Serial.print(mq2AO);
  Serial.print(" | MQ2 DO: ");
  Serial.print(mq2DO);
  Serial.print(" | MQ7 AO: ");
  Serial.print(mq7AO);
  Serial.print(" | MQ7 DO: ");
  Serial.println(mq7DO);

  if (alarmAktif) {
    bunyikanAlarm();

    if (alarmBahaya && !notifikasiTerkirim) {
      String pesan = "PERINGATAN BAHAYA GAS/API!\n\n";
      pesan += "MQ2 AO: " + String(mq2AO) + "\n";
      pesan += "MQ2 DO: " + String(mq2DO) + "\n";
      pesan += "MQ7 AO: " + String(mq7AO) + "\n";
      pesan += "MQ7 DO: " + String(mq7DO) + "\n\n";

      if (mq2Bahaya && mq7Bahaya) {
        pesan += "Deteksi: MQ2 dan MQ7 aktif.";
      } else if (mq2Bahaya) {
        pesan += "Deteksi: MQ2 mendeteksi asap/gas.";
      } else if (mq7Bahaya) {
        pesan += "Deteksi: MQ7 mendeteksi gas CO.";
      }

      kirimTelegram(pesan);
      notifikasiTerkirim = true;
    }
  } else {
    matikanAlarm();
    notifikasiTerkirim = false;
    delay(500);
  }

  // Kirim data ke Thinger.io setiap 5 detik
  if (millis() - lastMqttPublish >= mqttPublishInterval) {
    kirimDataMQTT();
    lastMqttPublish = millis();
  }

  // Cek perintah Telegram
  if (millis() - lastTelegramCheck > telegramInterval) {
    int jumlahPesan = bot.getUpdates(bot.last_message_received + 1);

    while (jumlahPesan) {
      handleTelegramMessage(jumlahPesan);
      jumlahPesan = bot.getUpdates(bot.last_message_received + 1);
    }

    lastTelegramCheck = millis();
  }
}