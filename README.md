# ESP32-S3 CC1101 Rain-Controlled Awning System

This project uses an **ESP32-S3**, a **CC1101 433 MHz RF module**, a **rain sensor**, and a **Telegram bot** to monitor and automatically close a motorized awning.

The system listens to the original RF remote signal. When the awning is opened, the device stores the awning state as open. If rain is detected while the awning is open, the ESP32 automatically sends the recorded RF close signal and sends a notification via Telegram.

## Features

* ESP32-S3 based automation
* CC1101 433 MHz RF receiver/transmitter
* Detects open and close signals from the original awning remote
* Automatically sends RF close signal when rain is detected
* Telegram notifications
* Delayed/confirmed rain detection
* Automatically returns to RX mode after sending the RF signal

## Hardware Used

| Component                        | Description                                          |
| -------------------------------- | ---------------------------------------------------- |
| ESP32-S3 N16R8 Development Board | Main controller                                      |
| CC1101 433 MHz RF Module         | Used to receive and transmit RF signals              |
| 433 MHz Antenna                  | Connected to the SMA antenna connector on the CC1101 |
| Rain Sensor Module               | Used to detect rain/water                            |
| Jumper Wires                     | Female-to-female jumper wires                        |
| USB Power Adapter / Powerbank    | 5V power source                                      |
| Original Awning Remote           | Used to detect RF open/close signals                 |

## Wiring

### CC1101 to ESP32-S3 Wiring

| CC1101 Pin       | ESP32-S3 Pin  |
| ---------------- | ------------- |
| VCC              | 3V3           |
| GND              | GND           |
| GDO0             | GPIO4         |
| CSN / CS         | GPIO10        |
| SCK              | GPIO12        |
| MOSI / SI        | GPIO11        |
| MISO / SO / GDO1 | GPIO13        |
| GDO2             | Not connected |

> The CC1101 module must be powered with **3.3V**, not 5V.

### Rain Sensor to ESP32-S3 Wiring

| Rain Sensor Pin | ESP32-S3 Pin  |
| --------------- | ------------- |
| VCC             | 3V3           |
| GND             | GND           |
| DO              | GPIO5         |
| AO              | Not connected |

The code uses the digital output pin `DO` of the rain sensor.

Rain sensor logic:

```txt
LOW  = Rain detected
HIGH = Dry
```

The rain sensor pin is configured as:

```cpp
pinMode(PIN_RAIN, INPUT_PULLUP);
```

## Arduino IDE Settings

Recommended board settings:

```txt
Board: ESP32S3 Dev Module
USB CDC On Boot: Enabled
USB Mode: Hardware CDC and JTAG
Upload Mode: UART0 / Hardware CDC
Upload Speed: 921600 or 115200
Serial Monitor Baud Rate: 115200
```

## Required Arduino Libraries

Install the following libraries from the Arduino IDE Library Manager:

```txt
ELECHOUSE CC1101
UniversalTelegramBot
ArduinoJson
WiFi
WiFiClientSecure
```

Notes:

* `WiFi` and `WiFiClientSecure` usually come with the ESP32 board package.
* `UniversalTelegramBot` requires the `ArduinoJson` library.

## ESP32 Board Package Installation

ESP32 support must be installed in Arduino IDE.

Add the following URL in:

```txt
Arduino IDE > Preferences > Additional Boards Manager URLs
```

```txt
https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
```

Then install the following package from Boards Manager:

```txt
esp32 by Espressif Systems
```

## Code Configuration

Before uploading the code, update the following values:

```cpp
const char* WIFI_SSID = "WIFI_NAME";
const char* WIFI_PASS = "WIFI_PASSWORD";
const char* BOT_TOKEN = "TELEGRAM_BOT_TOKEN";
const char* CHAT_ID   = "TELEGRAM_CHAT_ID";
```

## Telegram Bot Setup

1. Open Telegram.
2. Search for `@BotFather`.
3. Create a new bot.
4. Copy the generated bot token.
5. Use `@userinfobot` to get your Telegram chat ID.
6. Add the token and chat ID to the related fields in the code.

## RF Settings

The project uses the following frequency:

```cpp
#define FREQ 433.92
```

The CC1101 module is configured for 433.92 MHz.

Used CC1101 pins:

```cpp
#define PIN_SCK   12
#define PIN_MISO  13
#define PIN_MOSI  11
#define PIN_CSN   10
#define PIN_GDO0   4
```

Rain sensor pin:

```cpp
#define PIN_RAIN 5
```

## How the System Works

1. ESP32 connects to the WiFi network.
2. The Telegram bot becomes active.
3. CC1101 is set to RX/receiver mode.
4. The system listens for RF signals from the original awning remote.
5. If the open signal is detected:

   * `awningOpen` becomes `true`.
   * A Telegram message is sent saying that the awning has opened.
6. If rain is detected for more than 3 seconds while the awning is open:

   * ESP32 sends the recorded RF close signal.
   * `awningOpen` becomes `false`.
   * A Telegram message is sent saying that the awning has closed.
7. After sending the close signal, CC1101 is switched back to RX/receiver mode.

## Main State Variables

| Variable        | Description                                               |
| --------------- | --------------------------------------------------------- |
| `awningOpen`    | Stores whether the system considers the awning open       |
| `previousRain`  | Stores the previous rain sensor state                     |
| `lastSendTime`  | Prevents the close command from being sent too frequently |
| `rainStartedAt` | Stores the time when rain detection started               |
| `lastRainLog`   | Controls the Serial Monitor debug log interval            |
