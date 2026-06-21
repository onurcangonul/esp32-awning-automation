#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>

// ====== FILL THIS SECTION ======
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
const char* BOT_TOKEN = "TELEGRAM_BOT_TOKEN";
const char* CHAT_ID   = "YOUR_CHAT_ID";
// ===============================

// CC1101 PINS
#define PIN_SCK   12
#define PIN_MISO  13
#define PIN_MOSI  11
#define PIN_CSN   10
#define PIN_GDO0   4

// RAIN SENSOR
#define PIN_RAIN   5

#define FREQ 433.92
#define MAXLEN 400

volatile unsigned long durations[MAXLEN];
volatile unsigned int durationCount = 0;
volatile unsigned long lastEdgeTime = 0;
volatile bool recording = false;

const int BITS = 39;

const uint8_t OPEN_BITS[BITS] = {
  1,1,0,1,1,0,0,1,0,1,1,1,0,0,0,0,1,1,0,0,
  1,1,0,1,0,0,0,0,0,1,0,1,0,0,1,1,0,0,1
};

const uint8_t CLOSE_BITS[BITS] = {
  1,1,0,1,1,0,0,1,0,1,1,1,0,0,0,0,1,1,0,0,
  1,1,0,1,0,0,0,0,0,1,0,1,0,0,0,1,0,0,0
};

const int CLOSE_RAW_LEN = 81;

const unsigned int CLOSE_RAW[CLOSE_RAW_LEN] = {
  4794,1473,724,350,735,343,366,715,703,347,740,345,366,699,384,696,
  728,354,369,694,738,342,714,362,726,349,360,706,370,716,373,693,
  359,734,719,336,726,347,384,711,367,690,727,348,733,347,369,715,
  704,370,358,710,369,700,382,694,379,710,342,721,737,341,365,715,
  724,350,359,705,371,715,372,693,734,345,366,724,358,695,364,715,
  719
};

WiFiClientSecure secured;
UniversalTelegramBot bot(BOT_TOKEN, secured);

bool awningOpen = false;
bool previousRain = false;

unsigned long lastSendTime = 0;
unsigned long rainStartedAt = 0;
unsigned long lastRainLog = 0;

void IRAM_ATTR onEdge() {
  if (!recording) return;

  unsigned long now = micros();

  if (durationCount < MAXLEN) {
    durations[durationCount] = now - lastEdgeTime;
    durationCount++;
  }

  lastEdgeTime = now;
}

void sendMessage(String message) {
  if (WiFi.status() == WL_CONNECTED) {
    bot.sendMessage(CHAT_ID, message, "");
  }
}

void radioRx() {
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setMHZ(FREQ);
  ELECHOUSE_cc1101.setRxBW(232.0);
  ELECHOUSE_cc1101.SetRx();

  pinMode(PIN_GDO0, INPUT);

  Serial.println("CC1101 set to RX mode.");
}

void radioResetRx() {
  ELECHOUSE_cc1101.Init();
  ELECHOUSE_cc1101.setGDO0(PIN_GDO0);
  radioRx();
}

void radioTx() {
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setMHZ(FREQ);
  ELECHOUSE_cc1101.setPA(12);
  ELECHOUSE_cc1101.SetTx();

  pinMode(PIN_GDO0, OUTPUT);
  digitalWrite(PIN_GDO0, LOW);
}

void sendCloseSignal(int repeatCount) {
  Serial.println("Sending close signal...");

  radioTx();
  delay(100);

  for (int repeat = 0; repeat < repeatCount; repeat++) {
    for (int i = 0; i < CLOSE_RAW_LEN; i++) {
      digitalWrite(PIN_GDO0, (i % 2 == 0) ? HIGH : LOW);
      delayMicroseconds(CLOSE_RAW[i]);
    }

    digitalWrite(PIN_GDO0, LOW);
    delayMicroseconds(7750);
  }

  digitalWrite(PIN_GDO0, LOW);
  delay(300);

  radioResetRx();

  Serial.println("Close signal finished, returned to RX mode.");
}

int decodeSignal(uint8_t* bitsOut, int maxBits) {
  durationCount = 0;
  lastEdgeTime = micros();
  recording = true;

  attachInterrupt(digitalPinToInterrupt(PIN_GDO0), onEdge, CHANGE);
  delay(250);
  recording = false;
  detachInterrupt(digitalPinToInterrupt(PIN_GDO0));

  int startIndex = -1;
  int endIndex = -1;

  for (unsigned int i = 0; i < durationCount; i++) {
    if (durations[i] > 6000) {
      if (startIndex < 0) {
        startIndex = i + 1;
      } else {
        endIndex = i;
        break;
      }
    }
  }

  if (startIndex < 0 || endIndex <= startIndex) {
    return 0;
  }

  int bitCount = 0;

  for (int i = startIndex + 2; i + 1 < endIndex && bitCount < maxBits; i += 2) {
    bitsOut[bitCount++] = (durations[i] > durations[i + 1]) ? 1 : 0;
  }

  return bitCount;
}

bool matchesBits(const uint8_t* a, const uint8_t* b, int count) {
  for (int i = 0; i < count; i++) {
    if (a[i] != b[i]) return false;
  }

  return true;
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("Connected. IP: ");
  Serial.println(WiFi.localIP());

  secured.setInsecure();
}

void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println();
  Serial.println("=== AWNING + TELEGRAM SYSTEM ===");

  pinMode(PIN_RAIN, INPUT_PULLUP);

  connectWiFi();

  ELECHOUSE_cc1101.setSpiPin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CSN);
  ELECHOUSE_cc1101.Init();

  if (!ELECHOUSE_cc1101.getCC1101()) {
    Serial.println("CC1101 not found!");
    sendMessage("❌ CC1101 not found. Check the wiring.");

    while (1) {
      delay(1000);
    }
  }

  Serial.println("CC1101 found.");

  ELECHOUSE_cc1101.setGDO0(PIN_GDO0);
  radioRx();

  sendMessage("✅ Awning system is online and ready. Rain monitoring has started.");
  Serial.println("Ready.");
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
    delay(500);
  }

  int rainPin = digitalRead(PIN_RAIN);

  // LOW = rain detected
  // HIGH = dry
  bool rainDetected = (rainPin == LOW);

  if (rainDetected != previousRain) {
    previousRain = rainDetected;

    if (rainDetected) {
      Serial.println("Rain seems to have started...");
    } else {
      Serial.println("Rain sensor is dry.");
    }
  }

  if (rainDetected) {
    if (rainStartedAt == 0) {
      rainStartedAt = millis();
    }
  } else {
    rainStartedAt = 0;
  }

  bool rainConfirmed = (rainStartedAt != 0 && millis() - rainStartedAt > 3000);

  if (millis() - lastRainLog > 5000) {
    lastRainLog = millis();

    Serial.print("RAIN PIN: ");
    Serial.print(rainPin);
    Serial.print(" | rainDetected: ");
    Serial.print(rainDetected ? "YES" : "NO");
    Serial.print(" | awningOpen: ");
    Serial.println(awningOpen ? "YES" : "NO");
  }

  float rssi = ELECHOUSE_cc1101.getRssi();

  if (rssi > -95) {
    uint8_t bits[64];

    int bitCount = decodeSignal(bits, 64);

    if (bitCount >= BITS) {
      if (matchesBits(bits, OPEN_BITS, BITS)) {
        if (!awningOpen) {
          sendMessage("🔆 Awning opened. I will close it automatically if rain is detected.");
        }

        awningOpen = true;

        Serial.println(">> OPEN received -> AWNING OPEN");
      } 
      else if (matchesBits(bits, CLOSE_BITS, BITS)) {
        awningOpen = false;

        Serial.println(">> CLOSE received -> AWNING CLOSED");
      }
    }
  }

  if (awningOpen && rainConfirmed && (millis() - lastSendTime > 8000)) {
    sendMessage("🌧️ Rain detected, closing the awning...");
    Serial.println("!! RAIN -> closing awning");

    sendCloseSignal(10);

    awningOpen = false;
    lastSendTime = millis();

    sendMessage("✅ Awning closed.");
    Serial.println("!! Closed");
  }

  delay(20);
}