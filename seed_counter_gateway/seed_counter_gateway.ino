#define HELTEC_POWER_BUTTON
#include <heltec_unofficial.h>

// Set to 1 when compiling for Heltec WiFi LoRa 32 V4.
#define HELTEC_V4_BOARD 1

#if HELTEC_V4_BOARD
#include "../heltec_v4_pa.h"
#endif

// --------------------- ADC / Sensors (Heltec V4) ---------------------
static const int ADC_CTRL = 37;

static const int N = 5;
// Receiver board S1..S5 wired to these ADC pins:
static const int aPins[N] = {2, 3, 4, 5, 6};

#if HELTEC_V4_BOARD
#warning "Heltec V4 PA uses GPIO2. If S1 is wired to GPIO2, move it to a different ADC pin."
#endif

// Calibration
static const int CAL_SAMPLES = 30;             // a bit faster boot
static const uint32_t SAMPLE_DELAY_MS = 8;

// Thresholding (more sensitive)
static const float DROP_RATIO = 0.65f;         // blocked if value < baseline * DROP_RATIO
static const int   MIN_DROP   = 60;            // smaller absolute drop requirement

// Timing (faster response)
static const uint32_t DEBOUNCE_MS      = 8;
static const uint32_t CLEAR_HOLD_MS    = 40;    // re-arm sooner after clearing
static const uint32_t GROUP_LOCKOUT_MS = 600;   // fail-safe

// --------------------- LoRa Settings (MUST MATCH RX) ------------------
static const float LORA_FREQ_MHZ = 916.0;
static const float LORA_BW_KHZ   = 125.0;
static const uint8_t LORA_SF     = 9;
static const uint8_t LORA_CR     = 5;    // 4/5
static const int8_t  LORA_TX_DBM = 14;

// --------------------- State ---------------------
int baseline[N];
int threshold[N];

bool rawBlocked[N];
bool stableBlocked[N];
uint32_t lastRawChangeMs[N];

bool inEvent = false;
uint32_t eventStartMs = 0;
uint32_t lastAllClearMs = 0;

uint32_t totalCount = 0;

// FAST ADC read (single sample = fastest)
static inline int readAdcFast(int pin) {
  return analogRead(pin);
}

static bool allClearNow() {
  for (int i = 0; i < N; i++) if (stableBlocked[i]) return false;
  return true;
}

static void sendCountPacket(uint32_t countVal) {
  char pkt[64];
  snprintf(pkt, sizeof(pkt), "CNT|%lu|%lu", (unsigned long)countVal, (unsigned long)millis());

  Serial.print("LoRa TX: ");
  Serial.println(pkt);

  int state = radio.transmit(pkt);
  if (state != RADIOLIB_ERR_NONE) {
    Serial.print("LoRa TX failed, code=");
    Serial.println(state);
  }
}

void setup() {
  heltec_setup();
  Serial.begin(115200);
  delay(300);

#if HELTEC_V4_BOARD
  // Enable V4 external PA path before SX1262 init for proper TX range.
  heltec_v4_pa_init();
  Serial.println("Heltec V4 PA enabled");
#endif

  // Enable ADC block on Heltec V4
  pinMode(ADC_CTRL, OUTPUT);
  digitalWrite(ADC_CTRL, HIGH);

  analogReadResolution(12);           // 0..4095
  analogSetAttenuation(ADC_11db);

  // --- LoRa init ---
  int st = radio.begin(LORA_FREQ_MHZ, LORA_BW_KHZ, LORA_SF, LORA_CR,
                       RADIOLIB_SX126X_SYNC_WORD_PRIVATE, LORA_TX_DBM);
  Serial.print("radio.begin() -> ");
  Serial.println(st);
  if (st != RADIOLIB_ERR_NONE) {
    Serial.println("LoRa init failed. Check antenna + board selection.");
  }

  Serial.println("\n=== Gate Counter + LoRa TX (FAST) ===");
  Serial.println("Keep beams CLEAR for a moment... calibrating baseline.");

  // Calibrate baseline (CLEAR)
  for (int i = 0; i < N; i++) baseline[i] = 0;

  for (int s = 0; s < CAL_SAMPLES; s++) {
    for (int i = 0; i < N; i++) baseline[i] += readAdcFast(aPins[i]);
    delay(SAMPLE_DELAY_MS);
  }

  for (int i = 0; i < N; i++) {
    baseline[i] /= CAL_SAMPLES;

    int tRatio = (int)(baseline[i] * DROP_RATIO);
    int tAbs   = baseline[i] - MIN_DROP;
    threshold[i] = min(tRatio, tAbs);

    int v = readAdcFast(aPins[i]);
    rawBlocked[i] = (v < threshold[i]);
    stableBlocked[i] = rawBlocked[i];
    lastRawChangeMs[i] = millis();

    Serial.print("S"); Serial.print(i+1);
    Serial.print(" baseline="); Serial.print(baseline[i]);
    Serial.print(" threshold="); Serial.println(threshold[i]);
  }

  inEvent = !allClearNow(); // if blocked at boot, start locked
  lastAllClearMs = 0;

  Serial.println("Ready. Counts ONCE per object (any sensor triggers).");
}

void loop() {
  uint32_t now = millis();

  // Update debounced stableBlocked[]
  for (int i = 0; i < N; i++) {
    int v = readAdcFast(aPins[i]);
    bool b = (v < threshold[i]);

    if (b != rawBlocked[i]) {
      rawBlocked[i] = b;
      lastRawChangeMs[i] = now;
    }

    if ((now - lastRawChangeMs[i]) >= DEBOUNCE_MS && stableBlocked[i] != rawBlocked[i]) {
      stableBlocked[i] = rawBlocked[i];
    }
  }

  bool anyBlocked = false;
  for (int i = 0; i < N; i++) if (stableBlocked[i]) { anyBlocked = true; break; }

  if (!inEvent) {
    if (anyBlocked) {
      totalCount++;
      inEvent = true;
      eventStartMs = now;

      Serial.print("EVENT total=");
      Serial.println(totalCount);

      sendCountPacket(totalCount);
    }
  } else {
    // re-arm when all clear holds for CLEAR_HOLD_MS
    if (!anyBlocked) {
      if (lastAllClearMs == 0) lastAllClearMs = now;
      if ((now - lastAllClearMs) >= CLEAR_HOLD_MS) {
        inEvent = false;
        lastAllClearMs = 0;
        // Serial.println("REARM");
      }
    } else {
      lastAllClearMs = 0;
    }

    // failsafe timeout if weird stuck states and then clears
    if ((now - eventStartMs) >= GROUP_LOCKOUT_MS && !anyBlocked) {
      inEvent = false;
      lastAllClearMs = 0;
      // Serial.println("REARM (timeout)");
    }
  }

  // tiny delay for stability but still fast
  delay(1);
}
