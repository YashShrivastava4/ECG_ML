#define BLYNK_PRINT Serial
#define BLYNK_TEMPLATE_ID "TMPL3cWmMOxpH"
#define BLYNK_TEMPLATE_NAME "ECG Codex"
#define BLYNK_AUTH_TOKEN "KzpCYm7LFDQTWw-8v-LnZ-zTnAYCUcvK"

#include <WiFi.h>
#include <esp_wifi.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SIMULATE_ECG true

// ---------- WiFi config ----------
const char WIFI_SSID[] = "Y";
const char WIFI_PASS[] = "nahi dena";

// ---------- Pins ----------
static const int ECG_PIN = 34;
static const int LOD_PLUS_PIN = 15;
static const int LOD_MINUS_PIN = 32;
static const int SD_CS_PIN = 5;
static const int GREEN_LED_PIN = 26;
static const int RED_LED_PIN = 27;
static const int BUZZER_PIN = 33;
static const int PANIC_BTN_PIN = 25;

// ---------- OLED ----------
static const int SCREEN_WIDTH = 128;
static const int SCREEN_HEIGHT = 64;
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ---------- Timing ----------
static const unsigned long OLED_REFRESH_MS = 150;
static const unsigned long STATUS_SEND_MS = 1000;
static const unsigned long SD_LOG_MS = 1000;
static const unsigned long ALERT_COOLDOWN_MS = 12000;
static const unsigned long CLOUD_EVENT_COOLDOWN_MS = 60000;
static const unsigned long ADC_SETTLE_MS = 3000;
static const unsigned long PANIC_OLED_HOLD_MS = 2500;
static const unsigned long WIFI_POLL_MS = 500;
static const unsigned long WIFI_TIMEOUT_MS = 10000;
static const unsigned long WIFI_RETRY_MS = 30000;
static const unsigned long BLYNK_RETRY_MS = 15000;
static const unsigned long BLYNK_CONNECT_TIMEOUT_MS = 800;

// ---------- Filtering + detector ----------
static const float IIR_ALPHA_1 = 0.25f;
static const float IIR_ALPHA_2 = 0.08f;
static const float THRESH_RATIO = 0.40f;
static const float PEAK_ALPHA = 0.125f;
static const float BASE_ALPHA = 0.001f;
static const int SPIKE_GUARD = 500;
static const uint16_t RESET_MARGIN = 70;
static const unsigned long REFRACTORY_MS = 300;
static const unsigned long MIN_RR_MS = 200;
static const unsigned long MAX_RR_MS = 3000;
static const int SIM_THRESHOLD = 3200;
static const float HEARTBEAT_DECAY = 0.96f;
static const int HEARTBEAT_MAX = 100;
static const int SAT_HIGH_ADC = 4088;
static const int SAT_LOW_ADC = 8;
static const int SAT_COUNT_TRIP = 120;   // ~333 ms at 360 Hz
static const int SAT_COUNT_CLEAR = 20;   // hysteresis clear

// ---------- Blynk event codes ----------
const char EVENT_BRADY[] = "brady_alert";
const char EVENT_TACHY[] = "tachy_alert";
const char EVENT_LEADOFF[] = "lead_off_alert";
const char EVENT_PANIC[] = "panic_alert";

enum ConditionCode : uint8_t {
  COND_NORMAL = 0,
  COND_BRADY = 1,
  COND_TACHY = 2,
  COND_LEAD_OFF = 3,
  COND_PANIC = 4
};

enum AlertType : uint8_t {
  ALERT_NONE = 0,
  ALERT_BRADY = 1,
  ALERT_TACHY = 2,
  ALERT_LEAD_OFF = 3,
  ALERT_PANIC = 4
};

struct Step {
  uint16_t on;
  uint16_t off;
};

struct PatternState {
  const Step* pattern;
  uint8_t idx;
  bool phaseOn;
  unsigned long phaseStart;
  bool running;
};

// ---------- Alert patterns ----------
static const Step LED_TACHY[] = {{100, 70}, {100, 70}, {100, 70}, {0, 0}};
static const Step LED_BRADY[] = {{650, 260}, {650, 300}, {0, 0}};
static const Step LED_LEADOFF[] = {{55, 55}, {55, 55}, {55, 55}, {55, 55}, {55, 55}, {0, 0}};
static const Step LED_PANIC[] = {{120, 90}, {120, 90}, {420, 120}, {420, 220}, {0, 0}};

static const Step BUZ_TACHY[] = {{90, 90}, {90, 90}, {320, 180}, {0, 0}};
static const Step BUZ_BRADY[] = {{650, 250}, {650, 300}, {0, 0}};
static const Step BUZ_LEADOFF[] = {{55, 55}, {55, 55}, {55, 55}, {55, 55}, {55, 55}, {0, 0}};
static const Step BUZ_PANIC[] = {{90, 80}, {90, 80}, {90, 80}, {450, 130}, {1100, 200}, {0, 0}};

// ---------- Sampling state ----------
#if !SIMULATE_ECG
hw_timer_t* adcTimer = nullptr;
volatile bool isrSampleReady = false;
#endif

int ecgRaw = 0;
int ecgFiltered = 0;
int ecgMv = 0;
int threshold = SIM_THRESHOLD;
float iirStage1 = 2048.0f;
float iirStage2 = 2048.0f;
float baseEnvelope = 2048.0f;
float peakEnvelope = 2348.0f;
int previousRaw = 2048;

bool newSample = false;
unsigned long sampleTimestampMs = 0;
bool leadOff = false;
bool lastLeadOff = false;
int lodCounter = 0;
int satCounter = 0;
bool signalSaturated = false;
unsigned long leadOffSince = 0;

bool peakArmed = true;
unsigned long lastPeakTime = 0;

float bpmBuf[4] = {0, 0, 0, 0};
uint8_t bpmBufCount = 0;
uint8_t bpmBufIndex = 0;
int bpm = 0;
float beatPulse = 0.0f;
int heartbeatWave = 0;

ConditionCode condition = COND_NORMAL;
bool abnormal = false;

PatternState redLedState = {nullptr, 0, false, 0, false};
PatternState buzzerState = {nullptr, 0, false, 0, false};

unsigned long lastAlertMs[5] = {0, 0, 0, 0, 0};
unsigned long lastCloudEventMs[5] = {0, 0, 0, 0, 0};

bool panicFromApp = false;
bool panicPhysicalLatch = false;
unsigned long panicOledUntil = 0;

bool oledOk = false;
bool sdOk = false;
String logFilePath = "";

bool wifiConnecting = false;
bool wifiWasConnected = false;
bool blynkCfgDone = false;
unsigned long wifiAttemptStart = 0;
unsigned long lastWifiPoll = 0;
unsigned long lastWifiRetry = 0;
unsigned long lastBlynkRetry = 0;

unsigned long lastOledRefresh = 0;
unsigned long lastStatusSend = 0;
unsigned long lastSdLog = 0;
unsigned long lastDebugPrint = 0;
unsigned long nowMs = 0;

// ---------- Simulation ----------
#if SIMULATE_ECG
static const int SIM_WAVE_LEN = 16;
static const int SIM_WAVE[SIM_WAVE_LEN] = {
  2000, 2100, 2200, 2400, 2600, 3000, 3800, 3000,
  2600, 2300, 2100, 2000, 1900, 1850, 1900, 2000
};
int simIndex = 0;
unsigned long simLastStep = 0;
unsigned long simElapsedMs = 0;
#endif

// Converts condition enum to user-friendly text.
const char* conditionToText(ConditionCode c) {
  switch (c) {
    case COND_BRADY: return "Bradycardia";
    case COND_TACHY: return "Tachycardia";
    case COND_LEAD_OFF: return "Lead Off";
    case COND_PANIC: return "PANIC";
    default: return "Normal";
  }
}

// Clamps an integer into a provided range.
int clampInt(int value, int low, int high) {
  if (value < low) return low;
  if (value > high) return high;
  return value;
}

// Converts raw ADC count to centered millivolts.
float adcToMvFloat(int adcCount) {
  return ((adcCount / 4095.0f) * 3300.0f) - 1650.0f;
}

// Converts raw ADC count to rounded integer millivolts.
int adcToMvInt(int adcCount) {
  return (int)roundf(adcToMvFloat(adcCount));
}

// Seeds filter and envelope state after boot calibration.
void seedEnvelopesFromBase(int measuredBase) {
  iirStage1 = (float)measuredBase;
  iirStage2 = (float)measuredBase;
  baseEnvelope = (float)measuredBase;
  peakEnvelope = (float)(measuredBase + 300);
  threshold = measuredBase + (int)((peakEnvelope - baseEnvelope) * THRESH_RATIO);
  previousRaw = measuredBase;
}

// Resets BPM rolling-average state.
void clearBpmState() {
  bpm = 0;
  bpmBufCount = 0;
  bpmBufIndex = 0;
  for (uint8_t i = 0; i < 4; i++) {
    bpmBuf[i] = 0;
  }
  lastPeakTime = 0;
}

// ISR only marks that a new real ADC sample is ready.
#if !SIMULATE_ECG
void IRAM_ATTR onAdcTimer() {
  isrSampleReady = true;
}
#endif

// Starts a non-blocking pattern on the selected output pin.
void startPattern(PatternState& st, const Step* pattern, int pin) {
  st.pattern = pattern;
  st.idx = 0;
  st.phaseOn = true;
  st.phaseStart = nowMs;
  st.running = true;
  digitalWrite(pin, HIGH);
}

// Stops a running non-blocking output pattern.
void stopPattern(PatternState& st, int pin) {
  st.running = false;
  st.pattern = nullptr;
  st.idx = 0;
  st.phaseOn = false;
  digitalWrite(pin, LOW);
}

// Advances one LED/buzzer pattern state machine tick.
void runPattern(PatternState& st, int pin) {
  if (!st.running || st.pattern == nullptr) return;

  while (true) {
    const Step& step = st.pattern[st.idx];
    if (step.on == 0 && step.off == 0) {
      stopPattern(st, pin);
      return;
    }

    if (st.phaseOn) {
      if (nowMs - st.phaseStart >= step.on) {
        st.phaseOn = false;
        st.phaseStart = nowMs;
        digitalWrite(pin, LOW);
        if (step.off == 0) {
          st.idx++;
          st.phaseOn = true;
          st.phaseStart = nowMs;
          digitalWrite(pin, HIGH);
          continue;
        }
      }
      return;
    }

    if (nowMs - st.phaseStart >= step.off) {
      st.idx++;
      const Step& nextStep = st.pattern[st.idx];
      if (nextStep.on == 0 && nextStep.off == 0) {
        stopPattern(st, pin);
        return;
      }
      st.phaseOn = true;
      st.phaseStart = nowMs;
      digitalWrite(pin, HIGH);
      continue;
    }
    return;
  }
}

// Triggers the correct LED and buzzer alert pattern.
void triggerActuators(AlertType type) {
  switch (type) {
    case ALERT_BRADY:
      startPattern(redLedState, LED_BRADY, RED_LED_PIN);
      startPattern(buzzerState, BUZ_BRADY, BUZZER_PIN);
      break;
    case ALERT_TACHY:
      startPattern(redLedState, LED_TACHY, RED_LED_PIN);
      startPattern(buzzerState, BUZ_TACHY, BUZZER_PIN);
      break;
    case ALERT_LEAD_OFF:
      startPattern(redLedState, LED_LEADOFF, RED_LED_PIN);
      startPattern(buzzerState, BUZ_LEADOFF, BUZZER_PIN);
      break;
    case ALERT_PANIC:
      startPattern(redLedState, LED_PANIC, RED_LED_PIN);
      startPattern(buzzerState, BUZ_PANIC, BUZZER_PIN);
      break;
    default:
      break;
  }
}

// Sends human-readable alert text to Blynk V4.
void sendAlertText(const String& text) {
  if (Blynk.connected()) {
    Blynk.virtualWrite(V4, text);
  }
}

// Applies cloud event cooldown and sends Blynk event logs.
void maybeCloudEvent(AlertType type, const char* eventCode, const String& detail) {
  if (!Blynk.connected()) return;
  if (type == ALERT_NONE) return;
  if (nowMs - lastCloudEventMs[type] < CLOUD_EVENT_COOLDOWN_MS) return;

  Blynk.logEvent(eventCode, detail);
  lastCloudEventMs[type] = nowMs;
}

// Fires local + cloud alert flows with per-alert cooldown.
void maybeFireAlert(AlertType type, const char* eventCode, const String& alertText) {
  if (type == ALERT_NONE) return;
  if (nowMs - lastAlertMs[type] < ALERT_COOLDOWN_MS) return;

  triggerActuators(type);
  sendAlertText(alertText);
  maybeCloudEvent(type, eventCode, alertText);
  lastAlertMs[type] = nowMs;
}

// Handles state reset logic when lead-off changes.
void handleLeadOffTransition() {
  if (leadOff && !lastLeadOff) {
    leadOffSince = nowMs;
    peakArmed = true;
    clearBpmState();
  }

  if (!leadOff && lastLeadOff) {
    clearBpmState();
    peakArmed = true;
    seedEnvelopesFromBase(ecgFiltered);
  }

  if (leadOff && leadOffSince > 0 && nowMs - leadOffSince >= 2000) {
    bpm = 0;
  }
}

// Recomputes adaptive threshold from baseline and peak envelopes.
void recomputeThreshold() {
  float swing = peakEnvelope - baseEnvelope;
  if (swing < 80.0f) swing = 80.0f;
  threshold = (int)(baseEnvelope + THRESH_RATIO * swing);
}

// Tracks baseline slowly when signal is below threshold.
void updateBaselineEnvelope() {
  if (leadOff) return;
  if (nowMs < ADC_SETTLE_MS) return;

  if (ecgFiltered < threshold) {
    baseEnvelope += BASE_ALPHA * ((float)ecgFiltered - baseEnvelope);
  }
}

// Updates peak envelope using confirmed R-peak samples.
void updatePeakEnvelopeFromRPeak(int peakSample) {
  float peak = (float)peakSample;
  peakEnvelope = (1.0f - PEAK_ALPHA) * peakEnvelope + PEAK_ALPHA * peak;

  float minPeak = baseEnvelope + 120.0f;
  if (peakEnvelope < minPeak) peakEnvelope = minPeak;
}

// Pushes a new RR interval into the smoothed BPM buffer.
void pushBpmFromInterval(unsigned long rrMs) {
  float instBpm = 60000.0f / (float)rrMs;
  bpmBuf[bpmBufIndex] = instBpm;
  bpmBufIndex = (bpmBufIndex + 1) % 4;
  if (bpmBufCount < 4) bpmBufCount++;

  float sum = 0.0f;
  for (uint8_t i = 0; i < bpmBufCount; i++) sum += bpmBuf[i];
  bpm = (int)roundf(sum / (float)bpmBufCount);
}

// Detects R-peaks using threshold + hysteresis + refractory rules.
void detectRPeak() {
  if (!newSample) return;
  if (leadOff) return;

  if (peakArmed && ecgFiltered >= threshold) {
    unsigned long currentPeak = sampleTimestampMs;
    peakArmed = false;
    beatPulse = 1.0f;
    heartbeatWave = HEARTBEAT_MAX;
    updatePeakEnvelopeFromRPeak(ecgFiltered);
    recomputeThreshold();

    if (lastPeakTime == 0) {
      lastPeakTime = currentPeak;
      return;
    }

    unsigned long rr = currentPeak - lastPeakTime;
    if (rr >= REFRACTORY_MS && rr >= MIN_RR_MS && rr <= MAX_RR_MS) {
      pushBpmFromInterval(rr);
    }
    // Always advance timing anchor so one delayed/invalid interval
    // (for example during cloud reconnect) doesn't freeze BPM forever.
    lastPeakTime = currentPeak;
    return;
  }

  if (!peakArmed && ecgFiltered < (threshold - RESET_MARGIN)) {
    peakArmed = true;
  }
}

#if SIMULATE_ECG
// Returns simulation sample period for current stage.
int simDelayForElapsed(unsigned long elapsedMs) {
  unsigned long stage = elapsedMs % 35000UL;
  if (stage < 10000UL) return 78;    // Brady
  if (stage < 25000UL) return 52;    // Normal
  return 29;                         // Tachy
}
#endif

// Generates a decaying heartbeat pulse waveform from R-peak hits.
void updateHeartbeatWave() {
  if (leadOff) {
    beatPulse = 0.0f;
    heartbeatWave = 0;
    return;
  }

  if (!newSample) return;
  beatPulse *= HEARTBEAT_DECAY;
  if (beatPulse < 0.002f) beatPulse = 0.0f;
  heartbeatWave = clampInt((int)roundf(beatPulse * HEARTBEAT_MAX), 0, HEARTBEAT_MAX);
}

// Computes condition state and raises abnormal alerts.
void detectAbnormality() {
  if (nowMs < panicOledUntil) {
    abnormal = true;
    condition = COND_PANIC;
    return;
  }

  if (signalSaturated) {
    abnormal = true;
    condition = COND_LEAD_OFF;
    maybeFireAlert(ALERT_LEAD_OFF, EVENT_LEADOFF, "ECG saturated: check electrodes, RL lead, OUTPUT wiring");
    return;
  }

  if (leadOff) {
    abnormal = true;
    condition = COND_LEAD_OFF;
    maybeFireAlert(ALERT_LEAD_OFF, EVENT_LEADOFF, "Electrode lead disconnected");
    return;
  }

  abnormal = false;
  condition = COND_NORMAL;

  if (bpm == 0) return;

  if (bpm >= 100) {
    abnormal = true;
    condition = COND_TACHY;
    maybeFireAlert(ALERT_TACHY, EVENT_TACHY, String("Tachycardia detected. BPM=") + String(bpm));
  } else if (bpm >= 25 && bpm < 60) {
    abnormal = true;
    condition = COND_BRADY;
    maybeFireAlert(ALERT_BRADY, EVENT_BRADY, String("Bradycardia detected. BPM=") + String(bpm));
  }
}

// Returns true when green alive LED should be suppressed.
bool shouldSuppressGreenLed() {
  return abnormal || redLedState.running || buzzerState.running || (nowMs < panicOledUntil);
}

// Drives the non-blocking green alive LED indicator.
void runGreenLed() {
  static bool greenOn = false;
  static unsigned long phaseStart = 0;

  if (shouldSuppressGreenLed()) {
    greenOn = false;
    digitalWrite(GREEN_LED_PIN, LOW);
    return;
  }

  unsigned long onMs = 60;
  unsigned long offMs = 900;

  if (!greenOn) {
    if (nowMs - phaseStart >= offMs) {
      greenOn = true;
      phaseStart = nowMs;
      digitalWrite(GREEN_LED_PIN, HIGH);
    }
  } else {
    if (nowMs - phaseStart >= onMs) {
      greenOn = false;
      phaseStart = nowMs;
      digitalWrite(GREEN_LED_PIN, LOW);
    }
  }
}

// Runs all active actuator state machines.
void runActuators() {
  runPattern(redLedState, RED_LED_PIN);
  runPattern(buzzerState, BUZZER_PIN);
  runGreenLed();
}

// Draws temporary panic status page on OLED.
void renderPanicScreen() {
  if (!oledOk) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(0, 0);
  display.println("PANIC!");
  display.setTextSize(1);
  display.setCursor(0, 24);
  display.println("Emergency triggered");
  display.setCursor(0, 38);
  display.println("Alert sent to cloud");
  display.setCursor(0, 50);
  display.println("Stay still, help incoming");
  display.display();
}

// Draws main live ECG status page on OLED.
void renderNormalScreen() {
  if (!oledOk) return;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(0, 0);
  if (leadOff) display.print("BPM:---");
  else         display.print(String("BPM:") + String(bpm));

  display.setTextSize(1);
  display.setCursor(0, 20);
  display.print(conditionToText(condition));

  display.setCursor(0, 30);
  if (leadOff) {
    display.print("!! LEADS OFF !!");
  } else {
    display.print("ECG:");
    if (ecgMv >= 0) display.print("+");
    display.print(ecgMv);
    display.print("mV");
  }

  display.setCursor(0, 40);
  if (WiFi.status() != WL_CONNECTED) {
    display.print("WiFi: Offline");
  } else if (!Blynk.connected()) {
    display.print("Blynk: Offline");
  } else {
    display.print("Cloud: Online");
  }

  display.setCursor(0, 50);
  if (sdOk) {
    display.print("SD:");
    display.print(logFilePath);
  } else {
    display.print("SD:No card");
  }

  display.display();
}

// Throttles and updates OLED screen content.
void updateOled() {
  if (!oledOk) return;
  if (nowMs - lastOledRefresh < OLED_REFRESH_MS) return;
  lastOledRefresh = nowMs;

  if (nowMs < panicOledUntil) renderPanicScreen();
  else renderNormalScreen();
}

// Sends ECG and heartbeat waveforms to Blynk with rate limiting.
void sendBlynkWaveforms() {
  if (!Blynk.connected()) return;
  static uint16_t decimator = 0;
  if (!newSample) return;

#if SIMULATE_ECG
  decimator++;
  if (decimator < 2) return;
  decimator = 0;
#else
  decimator++;
  if (decimator < 36) return;
  decimator = 0;
#endif
  Blynk.beginGroup();
  Blynk.virtualWrite(V1, ecgMv);
  Blynk.virtualWrite(V5, heartbeatWave);
  Blynk.endGroup();
}

// Sends BPM and condition text to Blynk once per second.
void sendBlynkStatus() {
  if (!Blynk.connected()) return;
  if (nowMs - lastStatusSend < STATUS_SEND_MS) return;
  lastStatusSend = nowMs;
  const char* conditionText = conditionToText(condition);

  Blynk.virtualWrite(V0, bpm);
  Blynk.virtualWrite(V2, conditionText);
}

// Appends a CSV row to SD card at fixed cadence or manual override.
void logToSd(const String& condOverride = "") {
  if (!sdOk) return;
  if (condOverride.length() == 0 && nowMs - lastSdLog < SD_LOG_MS) return;
  if (condOverride.length() == 0) lastSdLog = nowMs;

  File f = SD.open(logFilePath.c_str(), FILE_APPEND);
  if (!f) return;

  bool hasOverride = condOverride.length() > 0;
  f.print(nowMs);
  f.print(",");
  f.print(ecgRaw);
  f.print(",");
  f.print(ecgFiltered);
  f.print(",");
  f.print(ecgMv);
  f.print(",");
  f.print(bpm);
  f.print(",");
  f.print(threshold);
  f.print(",");
  if (hasOverride) f.println(condOverride);
  else             f.println(conditionToText(condition));
  f.close();
}

// Picks the next available SD log filename.
String pickLogPath() {
  int idx = 1;
  while (true) {
    String p = "/ecg_" + String(idx) + ".csv";
    if (!SD.exists(p)) return p;
    idx++;
    if (idx > 10000) return "/ecg_overflow.csv";
  }
}

// Applies simple SD rotation when storage exceeds 90%.
void maybeRotateSd() {
  uint64_t total = SD.totalBytes();
  uint64_t used = SD.usedBytes();
  if (total == 0) return;

  float usage = (float)used / (float)total;
  if (usage > 0.90f && SD.exists("/ecg_1.csv")) {
    SD.remove("/ecg_1.csv");
  }
}

// Initializes SD card and creates the session CSV header.
void initSd() {
  if (!SD.begin(SD_CS_PIN)) {
    sdOk = false;
    return;
  }
  sdOk = true;
  maybeRotateSd();
  logFilePath = pickLogPath();

  File f = SD.open(logFilePath.c_str(), FILE_APPEND);
  if (f) {
    if (f.size() == 0) {
      f.println("ts_ms,ecg_raw,ecg_filt,ecg_mv,bpm,threshold,condition");
    }
    f.close();
  }
}

// Reads ECG ADC three times and returns averaged sample.
int adcReadAvg3() {
  int a = analogRead(ECG_PIN);
  int b = analogRead(ECG_PIN);
  int c = analogRead(ECG_PIN);
  return (a + b + c) / 3;
}

// Processes one real-mode sample tick when ISR flag is set.
void processRealSample() {
#if !SIMULATE_ECG
  newSample = false;
  if (!isrSampleReady) return;
  isrSampleReady = false;
  newSample = true;
  sampleTimestampMs = nowMs;

  ecgRaw = adcReadAvg3();

  bool satNow = (ecgRaw >= SAT_HIGH_ADC || ecgRaw <= SAT_LOW_ADC);
  if (satNow) satCounter = clampInt(satCounter + 1, 0, SAT_COUNT_TRIP + 80);
  else        satCounter = clampInt(satCounter - 2, 0, SAT_COUNT_TRIP + 80);

  if (!signalSaturated && satCounter >= SAT_COUNT_TRIP) signalSaturated = true;
  if (signalSaturated && satCounter <= SAT_COUNT_CLEAR) signalSaturated = false;

  bool rawLod = (digitalRead(LOD_PLUS_PIN) == HIGH || digitalRead(LOD_MINUS_PIN) == HIGH);
  if (rawLod) lodCounter = clampInt(lodCounter + 1, 0, 10);
  else        lodCounter = clampInt(lodCounter - 1, 0, 10);
  leadOff = (lodCounter >= 5) || signalSaturated;

  if (lodCounter == 0 && !signalSaturated) {
    int delta = ecgRaw - previousRaw;
    if (delta > SPIKE_GUARD) ecgRaw = previousRaw + SPIKE_GUARD;
    if (delta < -SPIKE_GUARD) ecgRaw = previousRaw - SPIKE_GUARD;
  }
  previousRaw = ecgRaw;

  if (lodCounter == 0 && !signalSaturated) {
    iirStage1 = IIR_ALPHA_1 * (float)ecgRaw + (1.0f - IIR_ALPHA_1) * iirStage1;
    iirStage2 = IIR_ALPHA_2 * iirStage1 + (1.0f - IIR_ALPHA_2) * iirStage2;
  }
  ecgFiltered = (int)roundf(iirStage2);
  ecgMv = adcToMvInt(ecgFiltered);

  updateBaselineEnvelope();
  recomputeThreshold();
#endif
}

// Advances simulation signal generator with catch-up scheduling.
void processSimSample() {
#if SIMULATE_ECG
  newSample = false;
  leadOff = false;
  // Catch-up simulation clock: prevents WiFi/Blynk blocking from distorting BPM.
  uint8_t steps = 0;
  while (steps < 24) {
    int delayMs = simDelayForElapsed(simElapsedMs);
    if ((unsigned long)(nowMs - simLastStep) < (unsigned long)delayMs) break;

    simLastStep += (unsigned long)delayMs;
    simElapsedMs = (simElapsedMs + (unsigned long)delayMs) % 35000UL;
    sampleTimestampMs = simLastStep;

    ecgRaw = SIM_WAVE[simIndex];
    ecgFiltered = ecgRaw;
    ecgMv = adcToMvInt(ecgFiltered);
    threshold = SIM_THRESHOLD;
    simIndex = (simIndex + 1) % SIM_WAVE_LEN;
    newSample = true;
    detectRPeak(); // process each simulated point, including intermediate catch-up points
    steps++;
  }
#endif
}

// Starts full panic flow from any trigger source.
void startPanicFlow(const char* source) {
  condition = COND_PANIC;
  abnormal = true;
  panicOledUntil = nowMs + PANIC_OLED_HOLD_MS;
  maybeFireAlert(ALERT_PANIC, EVENT_PANIC, String("PANIC trigger: ") + source);
  logToSd("PANIC");
}

// Handles physical + app panic input debouncing.
void checkPanicInputs() {
  bool pressed = (digitalRead(PANIC_BTN_PIN) == LOW);
  if (pressed && !panicPhysicalLatch) {
    panicPhysicalLatch = true;
    startPanicFlow("button");
  } else if (!pressed && panicPhysicalLatch) {
    panicPhysicalLatch = false;
  }

  if (panicFromApp) {
    panicFromApp = false;
    startPanicFlow("blynk");
  }
}

// Maintains non-blocking WiFi and Blynk reconnection loops.
void maintainWiFiAndBlynk() {
  static uint16_t blynkFailCount = 0;

  if (nowMs - lastWifiPoll < WIFI_POLL_MS) {
    if (Blynk.connected()) Blynk.run();
    return;
  }
  lastWifiPoll = nowMs;

  wl_status_t wifiStatus = WiFi.status();
  bool wifiConnected = (wifiStatus == WL_CONNECTED);

  if (wifiConnected && !wifiWasConnected) {
    esp_wifi_set_ps(WIFI_PS_NONE);
    wifiConnecting = false;
  }
  wifiWasConnected = wifiConnected;

  if (!wifiConnected) {
    if (wifiConnecting && nowMs - wifiAttemptStart > WIFI_TIMEOUT_MS) {
      WiFi.disconnect();
      wifiConnecting = false;
    }

    if (!wifiConnecting && nowMs - lastWifiRetry >= WIFI_RETRY_MS) {
      WiFi.mode(WIFI_STA);
      WiFi.begin(WIFI_SSID, WIFI_PASS);
      wifiConnecting = true;
      wifiAttemptStart = nowMs;
      lastWifiRetry = nowMs;
    }
    return;
  }

  if (!blynkCfgDone) {
    Blynk.config(BLYNK_AUTH_TOKEN);
    blynkCfgDone = true;
  }

  if (!Blynk.connected() && nowMs - lastBlynkRetry >= BLYNK_RETRY_MS) {
    bool ok = Blynk.connect(BLYNK_CONNECT_TIMEOUT_MS);
    if (!ok) {
      blynkFailCount++;
      if ((blynkFailCount % 5) == 0) {
        Serial.print("Blynk connect retry failed x");
        Serial.println(blynkFailCount);
      }
    } else {
      blynkFailCount = 0;
    }
    lastBlynkRetry = nowMs;
  }

  if (Blynk.connected()) {
    Blynk.run();
  }
}

// Prints compact runtime diagnostics over Serial.
void printDebugLine() {
  if (nowMs - lastDebugPrint < 2000) return;
  lastDebugPrint = nowMs;

  Serial.print("ECG=");
  Serial.print(ecgFiltered);
  Serial.print(" (");
  if (ecgMv >= 0) Serial.print("+");
  Serial.print(ecgMv);
  Serial.print("mV)");
  Serial.print(" | BPM=");
  Serial.print(bpm);
  Serial.print(" | HB=");
  Serial.print(heartbeatWave);
  Serial.print(" | SAT=");
  Serial.print(signalSaturated ? "yes" : "no");
  Serial.print(" | Thr=");
  Serial.print(threshold);
  Serial.print(" | Base=");
  Serial.print((int)roundf(baseEnvelope));
  Serial.print(" | Peak=");
  Serial.print((int)roundf(peakEnvelope));
  Serial.print(" | LOD=");
  Serial.print(leadOff ? "yes" : "no");
  if (nowMs < ADC_SETTLE_MS && !SIMULATE_ECG) Serial.print(" [SETTLING]");
  Serial.print(" | Cond=");
  Serial.println(conditionToText(condition));
}

// Handles app panic button input from Blynk V3.
BLYNK_WRITE(V3) {
  int v = param.asInt();
  if (v > 0) panicFromApp = true;
}

// Syncs panic control state after cloud reconnect.
BLYNK_CONNECTED() {
  Blynk.syncVirtual(V3);
}

// Initializes OLED and shows startup message.
void initDisplay() {
  Wire.begin(21, 22);
  oledOk = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (!oledOk) {
    oledOk = display.begin(SSD1306_SWITCHCAPVCC, 0x3D);
  }
  if (!oledOk) return;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("ECG Monitor v4.5");
  display.println("Calibrating...");
  display.println("Hold still");
  display.display();
}

// Calibrates baseline from boot-time ADC sampling.
int calibrateBaseline() {
#if SIMULATE_ECG
  return 2048;
#else
  long acc = 0;
  int valid = 0;
  for (int i = 0; i < 100; i++) {
    int s = analogRead(ECG_PIN);
    if (s > 600 && s < 3500) {
      acc += s;
      valid++;
    }
    delay(5);
  }
  if (valid == 0) {
    Serial.println("Calibration fallback to 2048 (signal invalid or saturated during boot)");
    return 2048;
  }
  return (int)(acc / valid);
#endif
}

// Configures GPIO modes for sensor, LEDs, buzzer, and panic button.
void setupPins() {
  pinMode(LOD_PLUS_PIN, INPUT_PULLDOWN);
  pinMode(LOD_MINUS_PIN, INPUT_PULLDOWN);
  pinMode(PANIC_BTN_PIN, INPUT_PULLUP);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(GREEN_LED_PIN, LOW);
  digitalWrite(RED_LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);
}

// Configures ADC settings and real-mode timer ISR.
void setupSampling() {
  analogReadResolution(12);
  analogSetAttenuation(ADC_ATTENDB_MAX);
#if !SIMULATE_ECG
  adcTimer = timerBegin(1000000);
  timerAttachInterrupt(adcTimer, &onAdcTimer);
  timerAlarm(adcTimer, 2778, true, 0);
#endif
}

// Arduino setup: initializes all subsystems and seeds state.
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nECG Monitor v4.5 starting...");

  setupPins();
  initDisplay();
  setupSampling();

  int measuredBase = calibrateBaseline();
  seedEnvelopesFromBase(measuredBase);

  Serial.print("Measured baseline: ");
  Serial.println(measuredBase);
  Serial.print("Initial peak seed: ");
  Serial.println((int)peakEnvelope);
  Serial.print("Initial threshold: ");
  Serial.println(threshold);
  Serial.println("Settling guard: 3s");

  initSd();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  wifiConnecting = true;
  wifiAttemptStart = millis();
  lastWifiRetry = wifiAttemptStart;

#if SIMULATE_ECG
  simLastStep = millis();
  simElapsedMs = 0;
#endif
}

// Arduino main loop: runs acquisition, detection, outputs, and cloud I/O.
void loop() {
  nowMs = millis();

  maintainWiFiAndBlynk();

#if SIMULATE_ECG
  processSimSample();
#else
  processRealSample();
#endif

  handleLeadOffTransition();
#if !SIMULATE_ECG
  detectRPeak();
#endif
  updateHeartbeatWave();
  checkPanicInputs();
  detectAbnormality();
  runActuators();

  sendBlynkWaveforms();
  sendBlynkStatus();
  logToSd();
  updateOled();
  printDebugLine();

  lastLeadOff = leadOff;
}
