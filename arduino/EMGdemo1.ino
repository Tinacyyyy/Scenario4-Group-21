// ===== Demo 1：单通道点击（v16） =====
// v16/v17 修复：电脑不读串口时，Leonardo 的串口输出会把程序卡住，看起来像要重新上传。
//          现在只有串口真的有人在读、并且缓冲区有空位时才打印，否则跳过打印，控制照常运行。
// A0 = 板子 TP3（经 20k），用力一下 = 左键点击（越过阈值的那一刻马上点）
// D2 接 GND = 允许控制鼠标（不接就只打印）；D3 碰 GND 或串口输入 'c' = 校准；'p' = 开/关打印
// 校准：LED 闪 3 下 -> 灭 3 秒（放松）-> 闪 1 下后常亮 5 秒（快速用力 3 下，像点击那样）-> 闪 2 下完成
#include <Mouse.h>

const int PIN_EMG = A0;
const int PIN_EN = 2, PIN_CAL = 3, LED = 13;

const float ON_N  = 0.35;            // 归一化后超过这个值 = 用力（点击）
const float OFF_N = 0.15;            // 低于这个值 = 放松
const unsigned long HOLD_MS = 300;   // 放松要保持这么久才算这一下结束（合并“弯过去+回来”的双峰）
const unsigned long MIN_GAP = 250;   // 两次点击最短间隔
const float MIN_RANGE = 0.06;        // 用力范围至少按 0.06 V 算，防止噪声被放大

float e = 0, base = 0, mvc = 1;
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

// 串口有人在读、而且发送缓冲区有空位才打印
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

  // 放松时基线慢慢往上跟，低于基线时快速往下跟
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
