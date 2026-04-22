#define HELTEC_POWER_BUTTON
#include <heltec_unofficial.h>

// Set to 1 when compiling for Heltec WiFi LoRa 32 V4.
#define HELTEC_V4_BOARD 1

#if HELTEC_V4_BOARD
#include "../heltec_v4_pa.h"
#endif

// --------------------- LoRa Settings (MUST MATCH TX) ------------------
static const float   LORA_FREQ_MHZ = 916.0;
static const float   LORA_BW_KHZ   = 125.0;
static const uint8_t LORA_SF       = 9;
static const uint8_t LORA_CR       = 5;   // 4/5
static const int8_t  LORA_TX_DBM   = 14;  // not critical for RX

// --------------------- OLED / Power ---------------------
// Heltec V3/V3.2 boards often require Vext enabled for OLED power.
// Common: GPIO36 controls Vext; LOW = ON
static const int VEXT_PIN = 36;

// --------------------- RX State ---------------------
volatile bool gotPacket = false;

uint32_t lastCount = 0;
uint32_t lastSenderMs = 0;
uint32_t lastRxLocalMs = 0;
bool hasCount = false;

void onReceiveISR() {
  gotPacket = true;
}

static bool parseCount(const String& msg, uint32_t &countOut, uint32_t &msOut) {
  // Expected format: CNT|<count>|<ms>
  if (!msg.startsWith("CNT|")) return false;

  int p1 = msg.indexOf('|');
  int p2 = msg.indexOf('|', p1 + 1);
  if (p1 < 0 || p2 < 0) return false;

  String sCount = msg.substring(p1 + 1, p2);
  String sMs    = msg.substring(p2 + 1);

  countOut = (uint32_t)sCount.toInt();
  msOut    = (uint32_t)sMs.toInt();
  return true;
}

static void drawScreen() {
  display.clear();
  display.setTextAlignment(TEXT_ALIGN_CENTER);

  // Line 1: Title
  display.setFont(ArialMT_Plain_10);
  display.drawString(64, 0, "TreeTrack");

  // Line 2: Big counter
  display.setFont(ArialMT_Plain_24);
  if (hasCount) {
    display.drawString(64, 18, String(lastCount));
  } else {
    display.drawString(64, 18, "--");
  }

  // Line 3: Subtitle
  display.setFont(ArialMT_Plain_10);
  display.drawString(64, 52, "Counted seeds");

  display.display();
}


void setup() {
  // 1) Enable Vext for OLED power (important on many V3 boards)
  pinMode(VEXT_PIN, OUTPUT);
  digitalWrite(VEXT_PIN, LOW);  // LOW = ON
  delay(100);

  // 2) Heltec init (display + radio pin config)
  heltec_setup();

  Serial.begin(115200);
  delay(200);

#if HELTEC_V4_BOARD
  // Enable V4 external PA path before SX1262 init.
  heltec_v4_pa_init();
  Serial.println("Heltec V4 PA enabled");
#endif

  // Quick OLED sanity
  drawScreen();

  // 3) LoRa init (must match TX)
  int st = radio.begin(
    LORA_FREQ_MHZ,
    LORA_BW_KHZ,
    LORA_SF,
    LORA_CR,
    RADIOLIB_SX126X_SYNC_WORD_PRIVATE,
    LORA_TX_DBM
  );

  Serial.print("radio.begin() -> ");
  Serial.println(st);

  if (st != RADIOLIB_ERR_NONE) {
    Serial.println("LoRa init FAILED (antenna/board/settings).");

    display.clear();
    display.setFont(ArialMT_Plain_10);
    display.drawString(0, 0, "LoRa init FAILED");
    display.drawString(0, 12, "Check antenna/settings");
    display.display();
    return;
  }

  // 4) Start RX
  radio.setDio1Action(onReceiveISR);
  st = radio.startReceive();

  Serial.print("radio.startReceive() -> ");
  Serial.println(st);

  drawScreen();
}

void loop() {
  // Periodic refresh to keep "age" updating
  static uint32_t lastUi = 0;
  if (millis() - lastUi >= 200) {
    drawScreen();
    lastUi = millis();
  }

  if (!gotPacket) {
    delay(5);
    return;
  }

  gotPacket = false;

  String msg;
  int st = radio.readData(msg);

  // Restart RX ASAP
  radio.startReceive();

  if (st != RADIOLIB_ERR_NONE) {
    Serial.print("readData failed, code=");
    Serial.println(st);
    return;
  }

  Serial.print("RX: ");
  Serial.println(msg);

  uint32_t c = 0, ms = 0;
  if (parseCount(msg, c, ms)) {
    lastCount = c;
    lastSenderMs = ms;
    lastRxLocalMs = millis();
    hasCount = true;

    Serial.print("Parsed count=");
    Serial.print(lastCount);
    Serial.print(" sender_ms=");
    Serial.println(lastSenderMs);

    // Update immediately on packet
    drawScreen();
  }
}
