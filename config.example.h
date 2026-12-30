// Copy this file to config.h and fill in your own values.
// config.h is git-ignored, so your secrets stay on your machine.
#pragma once

// Wi-Fi network the board joins (2.4 GHz only on the ESP8266).
#define WIFI_SSID "your-wifi-name"
#define WIFI_PASSWORD "your-wifi-password"

// Token from @BotFather.
#define BOT_TOKEN "123456789:replace-with-your-bot-token"

// The only chat allowed to control the bot, and where notifications go.
// Send a message to @userinfobot to find your numeric ID.
#define OWNER_CHAT_ID "123456789"

// Wiring.
#define DHT_PIN D4
#define DHT_TYPE DHT22
#define RELAY_PIN D3
#define RELAY_ON_LEVEL HIGH // use LOW for an active-low relay module

// Timing, in milliseconds.
#define HUMIDITY_CHECK_MS 40000UL // how often the relay decision is re-evaluated
#define STATS_INTERVAL_MS 900000UL // how often a status message is sent

// 1 = check Telegram's TLS certificate (needs the clock set over NTP).
// 0 = skip the check; anyone on your network could then read the bot token.
#define VERIFY_TELEGRAM_CERT 1
