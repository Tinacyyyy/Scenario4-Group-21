// ===== Demo 2：双通道上下移动（精细版 v17） =====
// v16/v17 修复：电脑不读串口时，Leonardo 的串口输出会把程序卡住，看起来像要重新上传。
//          现在只有串口真的有人在读、并且缓冲区有空位时才打印，否则跳过打印，控制照常运行。
// 按 rubric：两个通道各管一个方向，看“精细移动、不冲过头”
// 改动：速度更慢更线性（1–6 像素/次），两路都按“稳住用力 5 秒”校准，
//       并保留：切换通道先空读、基线跟踪、校准后暂停打印（'p' 恢复）
// A0 = 第一块板 TP3（经 20k）= 掌心侧屈肌 -> 往下
// A1 = 第二块板 TP3（经 20k）= 手背侧伸肌 -> 往上
// D2 接 GND = 允许控制鼠标（拔掉就只打印、不动鼠标）
// D3 碰一下 GND，或串口输入 'c' = 开始校准
// 校准：LED 闪 3 下 -> 灭 3 秒（放松）-> 亮 3 秒（往手心用力）
//       -> 闪 1 下 -> 亮 3 秒（往手背用力）-> 闪 2 下完成
#include <Mouse.h>

const int PIN_FLEX = A0, PIN_EXT = A1;
const int PIN_EN = 2, PIN_CAL = 3, LED = 13;

const float ON_N   = 0.30;  // 归一化后超过这个值才算用力
const float OFF_N  = 0.15;  // 低于这个值算放松
const float RATIO  = 1.3;   // 主动肌要比另一块大这么多倍才算这个方向
const unsigned long LOCK_MS = 350; // 一个方向结束后，另一方向锁定的时间（挡刹车那一下）
const int MIN_STEP = 1, MAX_STEP = 6;   // 精细控制：慢一点更好停住
const float MIN_RANGE = 0.06; // 用力范围至少当作 0.06V，防止把噪声放大成动作

float e0 = 0, e1 = 0;
float base0 = 0, base1 = 0, mvc0 = 1, mvc1 = 1;
bool calibrated = false;
bool streaming = true;          // 'p' 开关数据打印；校准完自动暂停，方便看结果
int state = 0;                 // +1 上, -1 下, 0 不动
unsigned long lastEnd = 0; int lastState = 0;

// 切换通道后先空读一次再读，避免上一路的电压“串”过来（20k 串联电阻时 ADC 采样电容来不及充放电）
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

// avg = 整段平均；max = 再平滑约 0.5 秒后的最大值（代表“能保持住的最大力”，不受尖峰影响）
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

// 准备提示：快闪 n 秒，告诉你"马上要开始了"
void getReady(int sec) {
  for (int i = 0; i < sec * 4; i++) { digitalWrite(LED, i % 2); delay(125); }
  digitalWrite(LED, LOW);
}

void calibrate() {
  float a0, a1, m0, m1, dummy;
  Serial.println("# get ready to RELAX");
  getReady(3);                                   // 快闪 3 秒：准备放松
  digitalWrite(LED, LOW);  Serial.println("# relax 3s");
  measure(3000, base0, base1, dummy, dummy);

  Serial.println("# get ready: BICEPS (A0)");
  getReady(3);                                   // 快闪 3 秒：准备二头肌
  digitalWrite(LED, HIGH); Serial.println("# biceps A0: hold steady 5s");
  measure(5000, a0, a1, m0, dummy);
  mvc0 = base0 + 0.6 * (m0 - base0);

  digitalWrite(LED, LOW);  Serial.println("# relax, get ready: WRIST UP (A1)");
  delay(2000);                                   // 灭 2 秒：先放松休息
  getReady(3);                                   // 快闪 3 秒：准备翘手腕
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
  m = b + range;          // 用力范围保持不变，跟着基线一起平移
}

float norm(float e, float b, float m) {
  float n = (e - b) / (m - b);
  return n < 0 ? 0 : (n > 2.0 ? 2.0 : n);
}

// 串口有人在读、而且发送缓冲区有空位才打印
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

  float n0 = norm(e0, base0, mvc0);   // 屈肌（下）
  float n1 = norm(e1, base1, mvc1);   // 伸肌（上）
  unsigned long now = millis();

  int want = 0;
  if (state == 0) {
    if (n1 > ON_N && n1 > RATIO * n0) want = +1;
    else if (n0 > ON_N && n0 > RATIO * n1) want = -1;
    // 刚结束一个方向时，锁住相反方向（挡住回程刹车的那一下）
    if (want != 0 && want == -lastState && now - lastEnd < LOCK_MS) want = 0;
  } else if (state == +1) {
    want = (n1 > OFF_N && n1 > n0) ? +1 : 0;
  } else {
    want = (n0 > OFF_N && n0 > n1) ? -1 : 0;
  }
  if (state != 0 && want == 0) { lastEnd = now; lastState = state; }
  state = want;

  // 基线跟踪：信号低于基线就快速往下跟；高于基线就一直很慢地往上跟（约 10 秒）
  // 这样放松电平漂高了也能自己恢复，不会一直卡在一个方向
  trackBase(base0, mvc0, e0);
  trackBase(base1, mvc1, e1);

  int dy = 0;
  if (state != 0) {
    float n = (state == 1) ? n1 : n0;
    float f = (n - OFF_N) / (1.0 - OFF_N); if (f < 0) f = 0; if (f > 1) f = 1;
    dy = MIN_STEP + f * (MAX_STEP - MIN_STEP);
    if (digitalRead(PIN_EN) == LOW) Mouse.move(state * dy, 0);  // 左右移动
  }
  digitalWrite(LED, state != 0);

  if (!streaming || !canPrint()) { delay(10); return; }
  Serial.print("flex:"); Serial.print(n0, 2);
  Serial.print(",ext:"); Serial.print(n1, 2);
  Serial.print(",on:"); Serial.print(ON_N, 2);
  Serial.print(",dir:"); Serial.println(state * 0.5, 1);
  delay(10);
}