#pragma once

#include <Arduino.h>

// Heltec WiFi LoRa 32 V4 (SX1262 + external GC1109 front-end):
// These control pins must be driven HIGH to enable the PA path.
static constexpr uint8_t HELTEC_V4_PA_CSD_PIN  = 2;   // CSD / FEM enable
static constexpr uint8_t HELTEC_V4_PA_VFEM_PIN = 7;   // VFEM power enable
static constexpr uint8_t HELTEC_V4_PA_CPS_PIN  = 46;  // CPS / PA mode

static inline void heltec_v4_pa_init() {
  pinMode(HELTEC_V4_PA_CSD_PIN, OUTPUT);
  pinMode(HELTEC_V4_PA_VFEM_PIN, OUTPUT);
  pinMode(HELTEC_V4_PA_CPS_PIN, OUTPUT);

  digitalWrite(HELTEC_V4_PA_CSD_PIN, HIGH);
  digitalWrite(HELTEC_V4_PA_VFEM_PIN, HIGH);
  digitalWrite(HELTEC_V4_PA_CPS_PIN, HIGH);

  // Give the RF front-end a moment to settle before radio.begin().
  delay(5);
}
