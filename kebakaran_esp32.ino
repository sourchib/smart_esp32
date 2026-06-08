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
// AO < 3000  = AMAN
// AO >= 3000 = BAHAYA
int batasMQ2 = 3000;
int batasMQ7 = 3000;

// ================= VARIABLE =================
unsigned long lastTelegramCheck = 0;
const unsigned long telegramInterval = 3000;

unsigned long lastMqttPublish = 0;
const unsigned long mqttPublishInterval = 5000;

bool alarmManual = false;
bool notifikasiTerkirim = false;

int mq2AO = 0;
int mq7AO = 0;

int mq2DOFisik = 0;
int mq7DOFisik = 0;

int mq2DOLogika = 1;
int mq7DOLogika = 1;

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

// ================= FUNGSI ALARM PASSIVE BUZZER =================
void bunyikanAlarm() {
  digitalWrite(LED_PIN, HIGH);

  tone(BUZZER_PIN, 3000);
  delay(300);

  noTone(BUZZER_PIN);
  delay(150);
}

void matikanAlarm() {
  digitalWrite(LED_PIN, LOW);
  noTone(BUZZER_PIN);
}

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
      pesan += "/reset - Reset notifikasi alarm\n\n";
      pesan += "Logika:\n";
      pesan += "AO < 3000 = AMAN, buzzer OFF, LED OFF\n";
      pesan += "AO >= 3000 = BAHAYA, buzzer ON, LED ON\n";
      pesan += "DO Logika 1 = AMAN\n";
      pesan += "DO Logika 0 = BAHAYA\n";

      bot.sendMessage(chat_id, pesan, "");
    }

    else if (text == "/status") {
      String status = "Status Sensor ESP32\n\n";

      status += "MQ2 AO: " + String(mq2AO) + "\n";
      status += "MQ2 DO Fisik: " + String(mq2DOFisik) + "\n";
      status += "MQ2 DO Logika: " + String(mq2DOLogika) + "\n";
      status += "MQ2 Status: ";
      status += mq2Bahaya ? "BAHAYA" : "AMAN";
      status += "\n\n";

      status += "MQ7 AO: " + String(mq7AO) + "\n";
      status += "MQ7 DO Fisik: " + String(mq7DOFisik) + "\n";
      status += "MQ7 DO Logika: " + String(mq7DOLogika) + "\n";
      status += "MQ7 Status: ";
      status += mq7Bahaya ? "BAHAYA" : "AMAN";
      status += "\n\n";

      if (alarmBahaya) {
        status += "Kondisi: BAHAYA GAS/ASAP\n";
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

  Serial.println();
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
  StaticJsonDocument<512> doc;

  doc["mq2_ao"] = mq2AO;
  doc["mq2_do_fisik"] = mq2DOFisik;
  doc["mq2_do_logika"] = mq2DOLogika;
  doc["mq2_status"] = mq2Bahaya ? "BAHAYA" : "AMAN";

  doc["mq7_ao"] = mq7AO;
  doc["mq7_do_fisik"] = mq7DOFisik;
  doc["mq7_do_logika"] = mq7DOLogika;
  doc["mq7_status"] = mq7Bahaya ? "BAHAYA" : "AMAN";

  doc["batas_mq2"] = batasMQ2;
  doc["batas_mq7"] = batasMQ7;

  doc["alarm_bahaya"] = alarmBahaya;
  doc["alarm_manual"] = alarmManual;
  doc["led"] = digitalRead(LED_PIN);

  char payload[512];
  serializeJson(doc, payload, sizeof(payload));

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

  kirimTelegram("ESP32 Alarm Kebakaran aktif. AO < 3000 = AMAN, AO >= 3000 = BAHAYA.");
}

// ================= LOOP =================
void loop() {
  if (!mqttClient.connected()) {
    reconnectMQTT();
  }

  mqttClient.loop();

  // ================= BACA SENSOR =================
  mq2AO = analogRead(MQ2_AO);
  mq7AO = analogRead(MQ7_AO);

  mq2DOFisik = digitalRead(MQ2_DO);
  mq7DOFisik = digitalRead(MQ7_DO);

  // ================= LOGIKA DETEKSI =================
  // AO < 3000  = AMAN
  // AO >= 3000 = BAHAYA

  if (mq2AO >= batasMQ2) {
    mq2DOLogika = 0;
    mq2Bahaya = true;
  } else {
    mq2DOLogika = 1;
    mq2Bahaya = false;
  }

  if (mq7AO >= batasMQ7) {
    mq7DOLogika = 0;
    mq7Bahaya = true;
  } else {
    mq7DOLogika = 1;
    mq7Bahaya = false;
  }

  alarmBahaya = mq2Bahaya || mq7Bahaya;

  bool alarmAktif = alarmBahaya || alarmManual;

  // ================= SERIAL MONITOR =================
  Serial.print("MQ2 AO: ");
  Serial.print(mq2AO);
  Serial.print(" | MQ2 DO Fisik: ");
  Serial.print(mq2DOFisik);
  Serial.print(" | MQ2 DO Logika: ");
  Serial.print(mq2DOLogika);
  Serial.print(" | MQ2 Status: ");
  Serial.print(mq2Bahaya ? "BAHAYA" : "AMAN");

  Serial.print(" || MQ7 AO: ");
  Serial.print(mq7AO);
  Serial.print(" | MQ7 DO Fisik: ");
  Serial.print(mq7DOFisik);
  Serial.print(" | MQ7 DO Logika: ");
  Serial.print(mq7DOLogika);
  Serial.print(" | MQ7 Status: ");
  Serial.print(mq7Bahaya ? "BAHAYA" : "AMAN");

  Serial.print(" || Alarm: ");
  Serial.println(alarmAktif ? "ON" : "OFF");

  // ================= ALARM =================
  if (alarmAktif) {
    bunyikanAlarm();

    if (alarmBahaya && !notifikasiTerkirim) {
      String pesan = "PERINGATAN BAHAYA GAS/ASAP!\n\n";

      pesan += "MQ2 AO: " + String(mq2AO) + "\n";
      pesan += "MQ2 DO Fisik: " + String(mq2DOFisik) + "\n";
      pesan += "MQ2 DO Logika: " + String(mq2DOLogika) + "\n";
      pesan += "MQ2 Status: ";
      pesan += mq2Bahaya ? "BAHAYA" : "AMAN";
      pesan += "\n\n";

      pesan += "MQ7 AO: " + String(mq7AO) + "\n";
      pesan += "MQ7 DO Fisik: " + String(mq7DOFisik) + "\n";
      pesan += "MQ7 DO Logika: " + String(mq7DOLogika) + "\n";
      pesan += "MQ7 Status: ";
      pesan += mq7Bahaya ? "BAHAYA" : "AMAN";
      pesan += "\n\n";

      if (mq2Bahaya && mq7Bahaya) {
        pesan += "Deteksi: MQ2 dan MQ7 aktif.\n";
      } else if (mq2Bahaya) {
        pesan += "Deteksi: MQ2 mendeteksi asap/gas.\n";
      } else if (mq7Bahaya) {
        pesan += "Deteksi: MQ7 mendeteksi gas CO.\n";
      }

      pesan += "\nAlarm lokal aktif.";

      kirimTelegram(pesan);
      notifikasiTerkirim = true;
    }
  } else {
    matikanAlarm();
    notifikasiTerkirim = false;
    delay(500);
  }

  // ================= KIRIM DATA MQTT =================
  if (millis() - lastMqttPublish >= mqttPublishInterval) {
    kirimDataMQTT();
    lastMqttPublish = millis();
  }

  // ================= CEK TELEGRAM =================
  if (millis() - lastTelegramCheck > telegramInterval) {
    int jumlahPesan = bot.getUpdates(bot.last_message_received + 1);

    while (jumlahPesan) {
      handleTelegramMessage(jumlahPesan);
      jumlahPesan = bot.getUpdates(bot.last_message_received + 1);
    }

    lastTelegramCheck = millis();
  }
}
