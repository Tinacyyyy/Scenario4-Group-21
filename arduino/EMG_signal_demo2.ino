// ===== Demo 2: Dual-channel EMG cursor control (v17) =====
// Prevent serial output from blocking the main control loop.
// Skip data streaming when the serial buffer is unavailable.
// Each EMG channel controls one direction of cursor movement.
// Linear speed control (1–6 steps) and 5-second contraction calibration.
// Includes ADC settling, adaptive baseline tracking and serial output control.
// A0: Channel 1, TP3 via a 20 kOhm resistor, negative movement.
// A1: Channel 2, TP3 via a 20 kOhm resistor, positive movement.
// D2: Connect to GND to enable mouse movement.
// D3: Connect briefly to GND or enter 'c' to start calibration.
// Calibration: relax for 3 seconds, then activate each muscle for 5 seconds.
// The LED provides calibration cues and flashes twice upon completion.
#include <Mouse.h>

const int PIN_FLEX = A0, PIN_EXT = A1;
const int PIN_EN = 2, PIN_CAL = 3, LED = 13;

const float ON_N = 0.30;  // Normalised activation threshold
const float OFF_N = 0.15; // Normalised relaxation threshold
const float RATIO = 1.3;  // Minimum signal dominance ratio for direction selection
const unsigned long LOCK_MS = 350; // Lockout period to prevent unintended reversal
const int MIN_STEP = 1, MAX_STEP = 6; // Cursor movement range for fine control
const float MIN_RANGE = 0.06; // Minimum voltage range to reduce noise sensitivity

float e0 = 0, e1 = 0;
float base0 = 0, base1 = 0, mvc0 = 1, mvc1 = 1;
bool calibrated = false;
bool streaming = true; // Toggle serial output with 'p'. Paused after calibration
int state = 0; // +1: right, -1: left, 0: stationary
unsigned long lastEnd = 0; int lastState = 0;

// Discard the first ADC reading after switching channels to reduce signal carryover.
float readV(int pin) {
  analogRead(pin); delayMicroseconds(200);
  return analogRead(pin) * 5.0 / 1023.0;
}

void updateEnv() {
  e0 = 0.8 * e0 + 0.2 * readV(PIN_FLEX);
  e1 = 0.9 * e1 + 0.1 * readV(PIN_EXT);
}

void blink(int n) {
  for (int i = 0; i < n; i++) { digitalWrite(LED, HIGH); delay(200); digitalWrite(LED, LOW); delay(200); }
}

// Calculate the mean signal and record the smoothed peak after the first 500 ms.
void measure(unsigned long ms, float &avg0, float &avg1, float &max0, float &max1) {
  unsigned long t0 = millis(); long n = 0; avg0 = avg1 = 0; max0 = max1 = 0;
  float s0 = e0, s1 = e1;
  while (millis() - t0 < ms) {
    updateEnv(); avg0 += e0; avg1 += e1; n++;
    s0 = 0.95 * s0 + 0.05 * e0; s1 = 0.95 * s1 + 0.05 * e1;
    if (millis() - t0 > 500) { if (s0 > max0) max0 = s0; if (s1 > max1) max1 = s1; }
    delay(10);
  }
  avg0 /= n; avg1 /= n;
}

// Flash the LED rapidly to indicate the upcoming calibration stage.
void getReady(int sec) {
  for (int i = 0; i < sec * 4; i++) { digitalWrite(LED, i % 2); delay(125); }
  digitalWrite(LED, LOW);
}

void calibrate() {
  float a0, a1, m0, m1, dummy;
  Serial.println("# get ready to RELAX");
  getReady(3);                                   // Flash the LED to prepare for relaxation.
  digitalWrite(LED, LOW);  Serial.println("# relax 3s");
  measure(3000, base0, base1, dummy, dummy);

  Serial.println("# get ready: BICEPS (A0)");
  getReady(3);                                   // Prepare for biceps contraction.
  digitalWrite(LED, HIGH); Serial.println("# biceps A0: hold steady 5s");
  measure(5000, a0, a1, m0, dummy);
  mvc0 = base0 + 0.6 * (m0 - base0);

  digitalWrite(LED, LOW);  Serial.println("# relax, get ready: WRIST UP (A1)");
  delay(2000);                                   // Allow 2 seconds of relaxation between contractions.
  getReady(3);                                   // Prepare for wrist extension.
  digitalWrite(LED, HIGH); Serial.println("# wrist extensors A1: hold steady 5s");
  measure(5000, a0, a1, dummy, m1);
  mvc1 = base1 + 0.5* (m1 - base1);

  digitalWrite(LED, LOW); blink(2);
  Serial.print("# base0="); Serial.print(base0, 3); Serial.print(" mvc0="); Serial.print(mvc0, 3);
  Serial.print(" base1="); Serial.print(base1, 3); Serial.print(" mvc1="); Serial.println(mvc1, 3);
  if (mvc0 - base0 < MIN_RANGE) { Serial.println("# WARNING: A0 range too small"); mvc0 = base0 + MIN_RANGE; }
  if (mvc1 - base1 < MIN_RANGE) { Serial.println("# WARNING: A1 range too small"); mvc1 = base1 + MIN_RANGE; }
  calibrated = true;
  streaming = false;
  Serial.println("# paused. type p to start printing data");
  state = 0;
}

void trackBase(float &b, float &m, float e) {
  float range = m - b;
  if (e < b) b = 0.95 * b + 0.05 * e;
  else       b = 0.999 * b + 0.001 * e;
  m = b + range;         // Preserve the calibrated signal range while adjusting the baseline.
}

float norm(float e, float b, float m) {
  float n = (e - b) / (m - b);
  return n < 0 ? 0 : (n > 2.0 ? 2.0 : n);
}

// Check the serial connection and available buffer space before streaming.
bool canPrint() { return Serial && Serial.availableForWrite() > 48; }

void setup() {
  pinMode(PIN_EN, INPUT_PULLUP); pinMode(PIN_CAL, INPUT_PULLUP); pinMode(LED, OUTPUT);
  Serial.begin(115200);
  Mouse.begin();
}

void loop() {
  if (Serial.available()) {
    char ch = Serial.read();
    if (ch == 'c') calibrate();
    if (ch == 'p') streaming = !streaming;
  }
  if (digitalRead(PIN_CAL) == LOW) { delay(300); calibrate(); }

  updateEnv();

  if (!calibrated) {
    digitalWrite(LED, (millis() / 500) % 2);
    if (canPrint()) {
      Serial.print("A0:"); Serial.print(e0, 3); Serial.print(",A1:"); Serial.println(e1, 3);
    }
    delay(10); return;
  }

  float n0 = norm(e0, base0, mvc0); // Normalised channel 1 signal (left)
  float n1 = norm(e1, base1, mvc1); // Normalised channel 2 signal (right)
  unsigned long now = millis();

  int want = 0;
  if (state == 0) {
    if (n1 > ON_N && n1 > RATIO * n0) want = +1;
    else if (n0 > ON_N && n0 > RATIO * n1) want = -1;
    // Temporarily block movement in the opposite direction to prevent unintended reversal.
    if (want != 0 && want == -lastState && now - lastEnd < LOCK_MS) want = 0;
  } else if (state == +1) {
    want = (n1 > OFF_N && n1 > n0) ? +1 : 0;
  } else {
    want = (n0 > OFF_N && n0 > n1) ? -1 : 0;
  }
  if (state != 0 && want == 0) { lastEnd = now; lastState = state; }
  state = want;

  // Track downward baseline changes rapidly and upward changes gradually.
  // Compensate for baseline drift to reduce unintended continuous movement.
  trackBase(base0, mvc0, e0);
  trackBase(base1, mvc1, e1);

  int dy = 0;
  if (state != 0) {
    float n = (state == 1) ? n1 : n0;
    float f = (n - OFF_N) / (1.0 - OFF_N); if (f < 0) f = 0; if (f > 1) f = 1;
    dy = MIN_STEP + f * (MAX_STEP - MIN_STEP);
    if (digitalRead(PIN_EN) == LOW) Mouse.move(state * dy, 0);  // Horizontal cursor movement
  }
  digitalWrite(LED, state != 0);

  if (!streaming || !canPrint()) { delay(10); return; }
  Serial.print("flex:"); Serial.print(n0, 2);
  Serial.print(",ext:"); Serial.print(n1, 2);
  Serial.print(",on:"); Serial.print(ON_N, 2);
  Serial.print(",dir:"); Serial.println(state * 0.5, 1);
  delay(10);
}
