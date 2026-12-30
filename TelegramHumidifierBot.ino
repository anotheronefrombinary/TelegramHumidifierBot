// Humidity controller for an ESP8266: a DHT22 sensor switches a humidifier
// through a relay, and a Telegram bot reports and takes commands.

#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <LittleFS.h>
#include <time.h>

#if __has_include("config.h")
#include "config.h"
#else
#error "Copy config.example.h to config.h and fill in your Wi-Fi, bot token and chat ID."
#endif

enum Mode { MODE_AUTO, MODE_ON, MODE_OFF };

void applyControl();
void notifyOwner(const String &message);

static const char *THRESHOLDS_FILE = "/thresholds.txt";
static const float DEFAULT_MIN_HUMIDITY = 40.0f;
static const float DEFAULT_MAX_HUMIDITY = 60.0f;
static const unsigned long BOT_POLL_MS = 1000UL;
static const unsigned long WIFI_WAIT_MS = 20000UL;
static const unsigned long CLOCK_WAIT_MS = 30000UL;
// In Auto mode the humidifier is switched off after this many failed sensor
// reads in a row, so a dead sensor cannot leave it running.
static const uint8_t MAX_SENSOR_FAILURES = 3;

WiFiClientSecure secureClient;
#if VERIFY_TELEGRAM_CERT
X509List telegramCert(TELEGRAM_CERTIFICATE_ROOT);
#endif
UniversalTelegramBot bot(BOT_TOKEN, secureClient);
DHT dht(DHT_PIN, DHT_TYPE);

float minHumidity = DEFAULT_MIN_HUMIDITY;
float maxHumidity = DEFAULT_MAX_HUMIDITY;
Mode mode = MODE_AUTO;
bool relayOn = false;
bool storageReady = false;
uint8_t sensorFailures = 0;
bool sensorFaultReported = false;

unsigned long lastHumidityCheck = 0;
unsigned long lastBotPoll = 0;
unsigned long lastStatsSent = 0;

const char *modeName() {
  switch (mode) {
    case MODE_ON: return "On";
    case MODE_OFF: return "Off";
    default: return "Auto";
  }
}

bool online() {
  return WiFi.status() == WL_CONNECTED;
}

void setRelay(bool on) {
  digitalWrite(RELAY_PIN, on ? RELAY_ON_LEVEL : !RELAY_ON_LEVEL);
  relayOn = on;
}

// A reading as text, or "უცნობია" (unknown) when the sensor did not answer.
String formatReading(float value, const char *unit) {
  if (isnan(value)) return String("უცნობია");
  return String(value) + unit;
}

void saveThresholds() {
  if (!storageReady) return;
  File file = LittleFS.open(THRESHOLDS_FILE, "w");
  if (!file) {
    Serial.println("Failed to open thresholds file for writing");
    return;
  }
  file.println(minHumidity);
  file.println(maxHumidity);
  file.close();
}

void loadThresholds() {
  if (!storageReady) return;
  File file = LittleFS.open(THRESHOLDS_FILE, "r");
  if (!file) return; // first boot: keep the defaults
  float storedMin = file.parseFloat();
  float storedMax = file.parseFloat();
  file.close();
  // An empty or damaged file parses as zeros; keep the defaults then.
  if (storedMin > 0 && storedMin < storedMax && storedMax <= 100) {
    minHumidity = storedMin;
    maxHumidity = storedMax;
  }
}

void notifyOwner(const String &message) {
  Serial.println(message);
  if (online()) bot.sendMessage(OWNER_CHAT_ID, message, "");
}

// Decide whether the humidifier should run, and switch it if that changed.
void applyControl() {
  bool want = relayOn;

  if (mode == MODE_ON) {
    want = true;
  } else if (mode == MODE_OFF) {
    want = false;
  } else {
    float humidity = dht.readHumidity();
    if (isnan(humidity)) {
      if (sensorFailures < MAX_SENSOR_FAILURES) sensorFailures++;
      if (sensorFailures >= MAX_SENSOR_FAILURES) {
        want = false;
        if (!sensorFaultReported) {
          sensorFaultReported = true;
          notifyOwner("სენსორიდან მონაცემების წაკითხვა ვერ ხერხდება. ავტო რეჟიმში დამატენიანებელი გამორთულია.");
        }
      }
    } else {
      sensorFailures = 0;
      sensorFaultReported = false;
      // Hysteresis: on below the minimum, off above the maximum, and
      // unchanged in between, so the relay does not chatter at one threshold.
      if (humidity < minHumidity) {
        want = true;
      } else if (humidity > maxHumidity) {
        want = false;
      }
    }
  }

  if (want != relayOn) {
    setRelay(want);
    notifyOwner(String("დამატენიანებელის ახალი მდგომარეობა: ") + (want ? "ON" : "OFF"));
  }
}

String statusMessage(const char *title, bool withThresholds) {
  String message = String(title) + "\n";
  message += "ტენიანობა: " + formatReading(dht.readHumidity(), "%") + "\n";
  message += "ტემპერატურა: " + formatReading(dht.readTemperature(), " °C") + "\n";
  message += String("სისტემის რეჟიმი: ") + modeName() + "\n";
  message += String("დამატენიანებელი: ") + (relayOn ? "On" : "Off");
  if (withThresholds) {
    message += "\nმაქს. დაშვებული ტენიანობა: " + String(maxHumidity);
    message += "\nმინ. დაშვებული ტენიანობა: " + String(minHumidity);
  }
  return message;
}

// The number after a command such as "/setmin 45", or 0 when there is none.
float commandValue(const String &text, unsigned int commandLength) {
  String value = text.substring(commandLength);
  value.trim();
  return value.toFloat();
}

void handleSetMode(const String &chatId, const String &text) {
  String requested = text.substring(8); // after "/setmode"
  requested.trim();

  if (requested.equalsIgnoreCase("Auto")) {
    mode = MODE_AUTO;
  } else if (requested.equalsIgnoreCase("On")) {
    mode = MODE_ON;
  } else if (requested.equalsIgnoreCase("Off")) {
    mode = MODE_OFF;
  } else {
    bot.sendMessage(chatId, "ასეთი რეჟიმი არ არსებობს. გამოიყენეთ Auto, On, Off.", "");
    return;
  }

  applyControl();
  bot.sendMessage(chatId, String("დამატენიანებელი: ") + modeName(), "");
}

void handleSetMin(const String &chatId, const String &text) {
  float value = commandValue(text, 7);
  if (value > 0 && value < maxHumidity) {
    minHumidity = value;
    saveThresholds();
    bot.sendMessage(chatId, "მინიმალური ტენიანობის დასაშვები დონე გახდა: " + String(value) + "%", "");
    applyControl();
  } else {
    bot.sendMessage(chatId, "არასწორი მნიშვნელობა. გამოიყენეთ დადებითი და ტენიანობის დაშვებულ მაქსიმუმზე ნაკლები რიცხვი.", "");
  }
}

void handleSetMax(const String &chatId, const String &text) {
  float value = commandValue(text, 7);
  if (value > minHumidity && value <= 100) {
    maxHumidity = value;
    saveThresholds();
    bot.sendMessage(chatId, "მაქსიმალური ტენიანობის დასაშვები დონე გახდა: " + String(value) + "%", "");
    applyControl();
  } else {
    bot.sendMessage(chatId, "არასწორი მნიშვნელობა. გამოიყენეთ დადებითი რიცხვი და ტენიანობის დაშვებულ მინიმუმზე მეტი რიცხვი.", "");
  }
}

void handleNewMessages(int count) {
  for (int i = 0; i < count; i++) {
    String chatId = bot.messages[i].chat_id;
    String text = bot.messages[i].text;

    // Only the owner may read the room or switch the humidifier.
    if (chatId != OWNER_CHAT_ID) {
      Serial.println("Ignored a message from chat " + chatId);
      continue;
    }

    if (text == "/start") {
      bot.sendMessage(chatId,
                      "გამარჯობა!.\nარსებული ბრძანებები:\n"
                      " /info - მიმდინარე მონაცემების ნახვა\n"
                      " /setmode On | Off | Auto - რეჟიმის დაყენება\n"
                      " /setmin - ტენიანობის მინიმალური დასაშვები დონის დაყენება\n"
                      " /setmax - ტენიანობის მაქსიმალური დასაშვები დონის დაყენება",
                      "");
    } else if (text == "/info") {
      bot.sendMessage(chatId, statusMessage("მიმდინარე მონაცემები", true), "");
      applyControl();
    } else if (text.startsWith("/setmode")) {
      handleSetMode(chatId, text);
    } else if (text.startsWith("/setmin")) {
      handleSetMin(chatId, text);
    } else if (text.startsWith("/setmax")) {
      handleSetMax(chatId, text);
    }
  }
}

void setup() {
  Serial.begin(9600);

  // Relay first, so the humidifier is off for the whole of start-up.
  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);

  dht.begin();

  storageReady = LittleFS.begin();
  if (!storageReady) Serial.println("LittleFS mount failed; thresholds will not be saved");
  loadThresholds();

  // Wait a while for Wi-Fi but do not hang without it: humidity control
  // runs offline, and the board keeps reconnecting in the background.
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long started = millis();
  while (!online() && millis() - started < WIFI_WAIT_MS) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(online() ? "WiFi connected" : "WiFi not connected yet");

  configTime(0, 0, "pool.ntp.org");
#if VERIFY_TELEGRAM_CERT
  // Certificate checks need a real date, so give NTP a moment to answer.
  secureClient.setTrustAnchors(&telegramCert);
  started = millis();
  while (online() && time(nullptr) < 24 * 3600 && millis() - started < CLOCK_WAIT_MS) {
    delay(200);
  }
#else
  secureClient.setInsecure();
#endif
}

void loop() {
  unsigned long now = millis();

  if (now - lastHumidityCheck >= HUMIDITY_CHECK_MS) {
    lastHumidityCheck = now;
    applyControl();
  }

  if (online() && now - lastBotPoll >= BOT_POLL_MS) {
    int count = bot.getUpdates(bot.last_message_received + 1);
    while (count) {
      handleNewMessages(count);
      count = bot.getUpdates(bot.last_message_received + 1);
    }
    lastBotPoll = millis();
  }

  if (online() && now - lastStatsSent >= STATS_INTERVAL_MS) {
    lastStatsSent = now;
    bot.sendMessage(OWNER_CHAT_ID, statusMessage("(აუტო) მიმდინარე მონაცემები:", false), "");
  }
}
