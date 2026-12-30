# TelegramHumidifierBot

A humidity controller for an ESP8266. A DHT22 sensor measures the room, a relay switches a humidifier, and a Telegram bot reports what is happening and takes commands.

The bot speaks Georgian.

## What it does

- **Keeps humidity in a band.** In Auto mode the humidifier switches on below the minimum and off above the maximum. Between the two it stays as it is, so the relay does not flick on and off around one threshold.
- **Reports over Telegram.** It sends a message whenever the humidifier switches, and a status message every 15 minutes.
- **Takes commands.** Read the current values, force the humidifier on or off, and change both thresholds from your phone.
- **Remembers thresholds.** They are stored on the board's flash and survive a power cut. The mode is not stored; after a restart it is Auto.
- **Answers only its owner.** Messages from any other chat are ignored.
- **Fails safe.** In Auto mode, three failed sensor reads in a row switch the humidifier off and send one warning.
- **Works without Wi-Fi.** Humidity control keeps running offline; only the Telegram side waits for the connection.

## Hardware

| Part | Notes |
|---|---|
| ESP8266 board | One with `D`-numbered pins, such as a NodeMCU or Wemos D1 mini |
| DHT22 (AM2302) sensor | Data pin on `D4` |
| Relay module | Input on `D3`, switching the humidifier's power |

Pins and the relay's active level are set in `config.h`.

`D3` and `D4` are boot-mode pins on the ESP8266. If the board does not start with your relay module attached, move the relay to another pin.

The relay switches mains voltage. Use a relay module rated for your humidifier and keep the mains side enclosed.

## Setup

1. Install the [Arduino IDE](https://www.arduino.cc/en/software) and add the ESP8266 board package (board manager URL `https://arduino.esp8266.com/stable/package_esp8266com_index.json`).
2. Install these libraries from the Library Manager: **UniversalTelegramBot**, **ArduinoJson**, **DHT sensor library** and **Adafruit Unified Sensor**.
3. Create a bot with [@BotFather](https://t.me/BotFather) and copy its token.
4. Find your numeric chat ID, for example by messaging [@userinfobot](https://t.me/userinfobot).
5. Copy `config.example.h` to `config.h` and fill in your Wi-Fi name and password, the bot token and your chat ID. `config.h` is git-ignored.
6. Open `TelegramHumidifierBot.ino`, select your board and upload.
7. Send `/start` to your bot.

The folder must be named `TelegramHumidifierBot` for the Arduino IDE to open the sketch, which is what you get when you clone this repository.

## Commands

| Command | What it does |
|---|---|
| `/start` | Lists the commands |
| `/info` | Humidity, temperature, mode, humidifier state and both thresholds |
| `/setmode Auto` | Follow the thresholds |
| `/setmode On` | Humidifier on until the mode changes |
| `/setmode Off` | Humidifier off until the mode changes |
| `/setmin 40` | Minimum humidity in percent; must be above 0 and below the maximum |
| `/setmax 60` | Maximum humidity in percent; must be above the minimum and at most 100 |

Defaults are 40% and 60%.

## Configuration

Everything adjustable is in `config.h`:

| Setting | Default | Meaning |
|---|---|---|
| `DHT_PIN`, `DHT_TYPE` | `D4`, `DHT22` | Sensor pin and model |
| `RELAY_PIN` | `D3` | Relay input pin |
| `RELAY_ON_LEVEL` | `HIGH` | Use `LOW` for an active-low relay module |
| `HUMIDITY_CHECK_MS` | 40 000 | How often the relay decision is re-evaluated |
| `STATS_INTERVAL_MS` | 900 000 | How often a status message is sent |
| `VERIFY_TELEGRAM_CERT` | `1` | Check Telegram's TLS certificate; needs the clock set over NTP |

If the bot never answers and the serial log shows the Wi-Fi is connected, try `VERIFY_TELEGRAM_CERT 0` to find out whether the certificate check is the cause. With the check off, someone on your network could read the bot token.

## What has been tested

- The sketch compiles without warnings in its own code for `esp8266:esp8266:nodemcuv2` with ESP8266 core 3.1.2, UniversalTelegramBot 1.3.0, ArduinoJson 7.4.3, DHT sensor library 1.4.7 and Adafruit Unified Sensor 1.2.0.
- The December 2026 rewrite has not been run on hardware. The 2024 version ran on the author's own device.

## History

The first version was written in March and April 2024. In December 2026 it was reworked: secrets moved out of the source into `config.h`, access limited to the owner's chat, the band between the thresholds made a real hysteresis, a fail-safe added for a dead sensor, and start-up changed so the controller no longer waits for Wi-Fi.

## Licence

MIT. See [LICENSE](LICENSE).
