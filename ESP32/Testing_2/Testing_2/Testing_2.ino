/*
  AD8232 quick test sketch (Serial Plotter only)
  - No WiFi, no Blynk, no OLED/LCD
  - Uses your wiring:
      AD8232 OUT  -> GPIO34
      AD8232 LO+  -> GPIO15
      AD8232 LO-  -> GPIO32
*/

#include <Arduino.h>

// ===== Pins (your project wiring) =====
static const int ECG_PIN   = 34;
static const int LO_PLUS   = 15;
static const int LO_MINUS  = 32;

// ===== Filter =====
static const int FILTER_SAMPLES = 10;
int sampleBuf[FILTER_SAMPLES];
int sampleIdx = 0;
long sampleSum = 0;
int filteredValue = 0;

// ===== Beat/BPM =====
int threshold = 2200;              // tune if needed
const int resetMargin = 100;
bool beatDetected = false;
unsigned long lastBeatTime = 0;
int bpm = 0;

// ===== Timing =====
unsigned long lastSampleUs = 0;
const unsigned long samplePeriodUs = 4000;   // 250 Hz
unsigned long lastPrintMs = 0;
const unsigned long printPeriodMs = 20;      // 50 Hz to Serial Plotter

void setup() {
  Serial.begin(115200);

  // ESP32 Core 3.x compatible attenuation
  analogReadResolution(12);
  analogSetAttenuation(ADC_ATTENDB_MAX);

  // LO pins as pulldown to avoid floating false lead-off
  pinMode(LO_PLUS, INPUT_PULLDOWN);
  pinMode(LO_MINUS, INPUT_PULLDOWN);

  // Seed moving-average buffer with initial sample
  int first = analogRead(ECG_PIN);
  for (int i = 0; i < FILTER_SAMPLES; i++) {
    sampleBuf[i] = first;
    sampleSum += first;
  }
  filteredValue = first;
}

void loop() {
  // Sample at fixed rate
  unsigned long nowUs = micros();
  if ((unsigned long)(nowUs - lastSampleUs) >= samplePeriodUs) {
    lastSampleUs = nowUs;

    bool leadOff = (digitalRead(LO_PLUS) == HIGH) || (digitalRead(LO_MINUS) == HIGH);

    int raw = analogRead(ECG_PIN);

    // Moving average (O(1) rolling sum)
    sampleSum -= sampleBuf[sampleIdx];
    sampleBuf[sampleIdx] = raw;
    sampleSum += raw;
    sampleIdx++;
    if (sampleIdx >= FILTER_SAMPLES) sampleIdx = 0;

    filteredValue = (int)(sampleSum / FILTER_SAMPLES);

    // Beat detection
    if (!leadOff) {
      if (filteredValue > threshold && !beatDetected) {
        beatDetected = true;
        unsigned long nowMs = millis();

        if (lastBeatTime > 0) {
          unsigned long interval = nowMs - lastBeatTime;
          if (interval > 0) {
            int instBpm = 60000 / (int)interval;
            bpm = (instBpm >= 40 && instBpm <= 180) ? instBpm : 0;
          }
        }
        lastBeatTime = nowMs;
      }

      if (filteredValue < (threshold - resetMargin)) {
        beatDetected = false;
      }
    } else {
      // If leads off, reset detection and BPM
      beatDetected = false;
      bpm = 0;
      lastBeatTime = 0;
    }
  }

  // Serial Plotter output (numeric channels only)
  // Channels: ECG, THR, BPM, LEAD_OFF
  unsigned long nowMs = millis();
  if ((unsigned long)(nowMs - lastPrintMs) >= printPeriodMs) {
    lastPrintMs = nowMs;

    int leadOffNum = ((digitalRead(LO_PLUS) == HIGH) || (digitalRead(LO_MINUS) == HIGH)) ? 1 : 0;

    Serial.print(filteredValue);
    Serial.print(",");
    Serial.print(threshold);
    Serial.print(",");
    Serial.print(bpm);
    Serial.print(",");
    Serial.println(leadOffNum);
  }
}
