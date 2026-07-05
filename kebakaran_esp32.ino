#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ================= WIFI =================
const char* ssid = "OPPO A54";
const char* password = "musisichristian813";

// Daftar CHAT ID Telegram yang boleh akses bot
String chatIDs[] = {
  "8216812972",
  "6286211138"
};

int jumlahChatID = 2;
#define BOT_TOKEN "8717102030:AAE8DYVMEPpw9B2UFn4nIItQG6fDE9xLFT0"
WiFiClientSecure secured_client;
UniversalTelegramBot bot(BOT_TOKEN, secured_client);

const char* mqtt_server = "backend.thinger.io";
const int mqtt_port = 1883;

const char* mqtt_user = "Exo179";
const char* mqtt_client_id = "esp32_alarm_kebakaran";
const char* mqtt_password = "nft3oVuepa__87kG";

const char* mqtt_topic = "v1/users/Exo179/devices/esp32_alarm_kebakaran/data";

WiFiClient espClient;
PubSubClient mqttClient(espClient);

// ================= LCD I2C =================
// LCD I2C:
// VCC -> 5V
// GND -> GND
// SDA -> GPIO21
// SCL -> GPIO22
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ================= PIN SENSOR =================
#define MQ2_AO 34
#define MQ2_DO 32

#define MQ7_AO 35
#define MQ7_DO 33

#define BUZZER_PIN 27
// LED
#define LED_MERAH 23
#define LED_HIJAU 26

// ================= BATAS SENSOR =================
// Sesuai permintaan:
// MQ2 > 1500 = EVACUATE
// MQ7 >= 1500 = EVACUATE
int batasMQ2 = 1500;
int batasMQ7 = 1500;

// ================= TIMER =================
unsigned long lastTelegramCheck = 0;
const unsigned long telegramInterval = 3000;

unsigned long lastMqttPublish = 0;
const unsigned long mqttPublishInterval = 5000;

unsigned long lastLcdUpdate = 0;
const unsigned long lcdInterval = 1000;

// ================= VARIABLE =================
bool alarmManual = false;
bool notifikasiTerkirim = false;

int mq2AO = 0;
int mq7AO = 0;

int mq2DOFisik = 0;
int mq7DOFisik = 0;

int mq2DOLogika = 1;
int mq7DOLogika = 1;

bool mq2Evacuate = false;
bool mq7Evacuate = false;
bool systemEvacuate = false;

// ================= CEK AKSES TELEGRAM =================
bool cekAkses(String chat_id) {
  for (int i = 0; i < jumlahChatID; i++) {
    if (chat_id == chatIDs[i]) {
      return true;
    }
  }
  return false;
}

// ================= LCD PRINT RAPI =================
void lcdPrintLine(int row, String text) {
  lcd.setCursor(0, row);

  if (text.length() > 16) {
    text = text.substring(0, 16);
  }

  while (text.length() < 16) {
    text += " ";
  }

  lcd.print(text);
}

// ================= UPDATE LCD =================
void updateLCD() {
  if (millis() - lastLcdUpdate >= lcdInterval) {
    if (systemEvacuate || alarmManual) {
      lcdPrintLine(0, "!!! EVACUATE !!!");

      String line2 = "M2:";
      line2 += String(mq2AO);
      line2 += " M7:";
      line2 += String(mq7AO);

      lcdPrintLine(1, line2);
    } else {
      lcdPrintLine(0, "STATUS NORMAL");

      String line2 = "M2:";
      line2 += String(mq2AO);
      line2 += " M7:";
      line2 += String(mq7AO);

      lcdPrintLine(1, line2);
    }

    lastLcdUpdate = millis();
  }
}

// ================= ALARM PASSIVE BUZZER =================
void bunyikanAlarm() {
  digitalWrite(LED_MERAH, HIGH);
  digitalWrite(LED_HIJAU, LOW);

  tone(BUZZER_PIN, 3000);
  delay(300);

  noTone(BUZZER_PIN);
  delay(150);
}

void matikanAlarm() {
  digitalWrite(LED_MERAH, LOW);
  digitalWrite(LED_HIJAU, HIGH);
  noTone(BUZZER_PIN);
}

// ================= KIRIM TELEGRAM =================
void kirimTelegram(String pesan) {
  for (int i = 0; i < jumlahChatID; i++) {
    bot.sendMessage(chatIDs[i], pesan, "");
    delay(500);
  }
}

// ================= HANDLE TELEGRAM =================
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
      pesan += "MQ2 AO > 1500 = EVACUATE\n";
      pesan += "MQ7 AO > 3000 = EVACUATE\n";

      bot.sendMessage(chat_id, pesan, "");
    }

    else if (text == "/status") {
      String status = "Status Sensor ESP32\n\n";

      status += "MQ2 AO: " + String(mq2AO) + "\n";
      status += "MQ2 DO Fisik: " + String(mq2DOFisik) + "\n";
      status += "MQ2 DO Logika: " + String(mq2DOLogika) + "\n";
      status += "MQ2 Status: ";
      status += mq2Evacuate ? "EVACUATE" : "NORMAL";
      status += "\n\n";

      status += "MQ7 AO: " + String(mq7AO) + "\n";
      status += "MQ7 DO Fisik: " + String(mq7DOFisik) + "\n";
      status += "MQ7 DO Logika: " + String(mq7DOLogika) + "\n";
      status += "MQ7 Status: ";
      status += mq7Evacuate ? "EVACUATE" : "NORMAL";
      status += "\n\n";

      status += "System Status: ";
      status += systemEvacuate ? "EVACUATE" : "NORMAL";
      status += "\n";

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

// ================= WIFI =================
void koneksiWiFi() {
  lcdPrintLine(0, "Connect WiFi...");
  lcdPrintLine(1, ssid);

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

  lcdPrintLine(0, "WiFi Terhubung");
  lcdPrintLine(1, WiFi.localIP().toString());
  delay(1500);
}

// ================= MQTT CONNECT =================
void reconnectMQTT() {
  while (!mqttClient.connected()) {
    Serial.print("Menghubungkan ke MQTT Thinger.io... ");

    lcdPrintLine(0, "Connect MQTT...");
    lcdPrintLine(1, "Thinger.io");

    bool connected = mqttClient.connect(
      mqtt_client_id,
      mqtt_user,
      mqtt_password
    );

    if (connected) {
      Serial.println("BERHASIL");
      lcdPrintLine(0, "MQTT Terhubung");
      lcdPrintLine(1, "Thinger.io OK");
      delay(1000);
    } else {
      Serial.print("GAGAL, rc=");
      Serial.print(mqttClient.state());
      Serial.println(" coba lagi 5 detik");

      lcdPrintLine(0, "MQTT Gagal");
      lcdPrintLine(1, "Retry 5 detik");
      delay(5000);
    }
  }
}

// ================= KIRIM DATA MQTT KE THINGER.IO =================
void kirimDataMQTT() {
  if(!mqttClient.connected()){
    Serial.println("MQTT belum terkoneksi");
    return;
  }

  StaticJsonDocument<768> doc;

  // ================= DATA MQ2 =================
  doc["mq2_ao"] = mq2AO;
  doc["mq2_do_fisik"] = mq2DOFisik;
  doc["mq2_do_logika"] = mq2DOLogika;
  doc["mq2_batas"] = batasMQ2;

  doc["mq2_status_text"] = mq2Evacuate ? "EVACUATE" : "NORMAL";
  doc["mq2_status_value"] = mq2Evacuate ? 1 : 0;

  // ================= DATA MQ7 =================
  doc["mq7_ao"] = mq7AO;
  doc["mq7_do_fisik"] = mq7DOFisik;
  doc["mq7_do_logika"] = mq7DOLogika;
  doc["mq7_batas"] = batasMQ7;

  doc["mq7_status_text"] = mq7Evacuate ? "EVACUATE" : "NORMAL";
  doc["mq7_status_value"] = mq7Evacuate ? 1 : 0;

  // ================= STATUS SISTEM =================
  doc["system_status_text"] = systemEvacuate ? "EVACUATE" : "NORMAL";
  doc["system_status_value"] = systemEvacuate ? 1 : 0;

  doc["evacuate_text"] = systemEvacuate ? "EVACUATE" : "NORMAL";
  doc["evacuate_value"] = systemEvacuate ? 1 : 0;

  doc["alarm_text"] = systemEvacuate ? "ON" : "OFF";
  doc["alarm_value"] = systemEvacuate ? 1 : 0;

  doc["alarm_manual_value"] = alarmManual ? 1 : 0;
  doc["led_merah"] = digitalRead(LED_MERAH);
  doc["led_hijau"] = digitalRead(LED_HIJAU);

  char payload[768];
  serializeJson(doc, payload, sizeof(payload));

  bool sukses = mqttClient.publish(mqtt_topic, payload);

  Serial.print("Payload: ");
  Serial.println(payload);

  if (sukses) {
    Serial.println("MQTT Publish Success");
  } else {
    Serial.print("MQTT Publish Failed, state = ");
    Serial.println(mqttClient.state());
  }
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();

  lcdPrintLine(0, "ESP32 FIRE");
  lcdPrintLine(1, "ALARM SYSTEM");
  delay(1500);

  pinMode(MQ2_AO, INPUT);
  pinMode(MQ2_DO, INPUT);

  pinMode(MQ7_AO, INPUT);
  pinMode(MQ7_DO, INPUT);

  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_MERAH, OUTPUT);
  pinMode(LED_HIJAU, OUTPUT);

  matikanAlarm();

  koneksiWiFi();

  secured_client.setInsecure();

  mqttClient.setServer(mqtt_server, mqtt_port);
  mqttClient.setKeepAlive(60);
  mqttClient.setSocketTimeout(10);
  mqttClient.setBufferSize(1024);

  reconnectMQTT();

  kirimTelegram("ESP32 Alarm aktif. MQTT Thinger.io, Telegram, dan LCD I2C terhubung.");

  lcdPrintLine(0, "Sistem Aktif");
  lcdPrintLine(1, "Monitoring...");
  delay(1000);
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

  // ================= LOGIKA EVACUATE =================
  // MQ2 AO > 1500 = EVACUATE
  // MQ7 AO > 3000 = EVACUATE

  mq2Evacuate = (mq2AO >= batasMQ2);
  mq7Evacuate = (mq7AO >= batasMQ7);

  mq2DOLogika = mq2Evacuate ? 0 : 1;
  mq7DOLogika = mq7Evacuate ? 0 : 1;

  systemEvacuate = mq2Evacuate || mq7Evacuate;

  bool alarmAktif = systemEvacuate || alarmManual;

  // ================= SERIAL MONITOR =================
  Serial.print("MQ2 AO: ");
  Serial.print(mq2AO);
  Serial.print(" | MQ2 Status: ");
  Serial.print(mq2Evacuate ? "EVACUATE" : "NORMAL");

  Serial.print(" || MQ7 AO: ");
  Serial.print(mq7AO);
  Serial.print(" | MQ7 Status: ");
  Serial.print(mq7Evacuate ? "EVACUATE" : "NORMAL");

  Serial.print(" || SYSTEM: ");
  Serial.print(systemEvacuate ? "EVACUATE" : "NORMAL");

  Serial.print(" || Alarm: ");
  Serial.println(alarmAktif ? "ON" : "OFF");

  // ================= UPDATE LCD =================
  updateLCD();

  // ================= ALARM =================
  if (alarmAktif) {
    bunyikanAlarm();

    if (systemEvacuate && !notifikasiTerkirim) {
      String pesan = "PERINGATAN EVACUATE!\n\n";

      pesan += "MQ2 AO: " + String(mq2AO) + "\n";
      pesan += "MQ2 Status: ";
      pesan += mq2Evacuate ? "EVACUATE" : "NORMAL";
      pesan += "\n\n";

      pesan += "MQ7 AO: " + String(mq7AO) + "\n";
      pesan += "MQ7 Status: ";
      pesan += mq7Evacuate ? "EVACUATE" : "NORMAL";
      pesan += "\n\n";

      pesan += "System Status: EVACUATE\n";
      pesan += "Alarm lokal aktif.";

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
