// ===== Demo 1：single click =====
// A0 = left click（click immediately after exceeding threshold）
// D2 connect to ground which control mouse(not click but only print if not connected) ）； 'c' = statrt calibration；'p' = start or pause print
// calibration：LED shine three times -> lights off（user relax）-> shine 1 time and keep shine 5s （quick strengthed three times like clicking 3 times）-> shine 2 finished
#include <Mouse.h>

const int PIN_EMG = A0;
const int PIN_EN = 2, PIN_CAL = 3, LED = 13;

const float ON_N  = 0.35;            // after normalization: click if exceed
const float OFF_N = 0.15;            // relax if not reach
const unsigned long HOLD_MS = 300;   // maintain relax time
const unsigned long MIN_GAP = 250;   // shortest time between clicking
const float MIN_RANGE = 0.06;        // mvc-base 
at least=float e = 0, base = 0, mvc = 1;
bool calibrated = false, streaming = true;
bool active = false; unsigned long offAt = 0, lastClick = 0;

float readV() { analogRead(PIN_EMG); delayMicroseconds(200); return analogRead(PIN_EMG) * 5.0 / 1023.0; }
void updateEnv() { e = 0.8 * e + 0.2 * readV(); }
void blink(int n) { for (int i = 0; i < n; i++) { digitalWrite(LED, HIGH); delay(200); digitalWrite(LED, LOW); delay(200); } }

void calibrate() {
  blink(3);
  digitalWrite(LED, LOW); Serial.println("# relax 3s");
  unsigned long t0 = millis(); long n = 0; float sum = 0;
  while (millis() - t0 < 3000) { updateEnv(); sum += e; n++; delay(10); }
  base = sum / n;
  blink(1);
  digitalWrite(LED, HIGH); Serial.println("# 3 quick presses in 5s");
  float peak = 0; t0 = millis();
  while (millis() - t0 < 5000) { updateEnv(); if (e > peak) peak = e; delay(10); }
  mvc = base + 0.7 * (peak - base);
  digitalWrite(LED, LOW); blink(2);
  Serial.print("# base="); Serial.print(base, 3); Serial.print(" mvc="); Serial.println(mvc, 3);
  if (mvc - base < MIN_RANGE) { Serial.println("# WARNING: range too small"); mvc = base + MIN_RANGE; }
  calibrated = true; streaming = false; active = false;
  Serial.println("# paused. type p to start printing data");
}

bool canPrint() { return Serial && Serial.availableForWrite() > 48; }

void setup() {
  pinMode(PIN_EN, INPUT_PULLUP); pinMode(PIN_CAL, INPUT_PULLUP); pinMode(LED, OUTPUT);
  Serial.begin(115200);
  Mouse.begin();
}

void loop() {
  if (Serial.available()) { char ch = Serial.read(); if (ch == 'c') calibrate(); if (ch == 'p') streaming = !streaming; }
  if (digitalRead(PIN_CAL) == LOW) { delay(300); calibrate(); }

  updateEnv();
  if (!calibrated) {
    digitalWrite(LED, (millis() / 500) % 2);
    if (canPrint()) {
      Serial.print("A0:"); Serial.println(e, 3);
    }
    delay(10); return;
  }

  //normalisation
  float nv = (e - base) / (mvc - base); if (nv < 0) nv = 0; if (nv > 2) nv = 2;
  unsigned long now = millis();
  int clicked = 0;

  if (!active && nv > ON_N) {
    active = true; offAt = now;
    if (now - lastClick > MIN_GAP) {
      if (digitalRead(PIN_EN) == LOW) Mouse.click(MOUSE_LEFT);
      lastClick = now; clicked = 1;
    }
  }
  if (active) {
    if (nv > OFF_N) offAt = now;
    else if (now - offAt > HOLD_MS) active = false;
  }

  // if muscle not detected in contraction state but increased, basleine will follow up slow,; when signal lower then baseline, baseline line track quick 
  float range = mvc - base;
  if (e < base) base = 0.95 * base + 0.05 * e;
  else if (!active) base = 0.999 * base + 0.001 * e;
  mvc = base + range;

  digitalWrite(LED, active);
  if (!streaming || !canPrint()) { delay(10); return; }
  Serial.print("emg:"); Serial.print(nv, 2);
  Serial.print(",on:"); Serial.print(ON_N, 2);
  Serial.print(",off:"); Serial.print(OFF_N, 2);
  Serial.print(",click:"); Serial.println(clicked);
  delay(10);
}
