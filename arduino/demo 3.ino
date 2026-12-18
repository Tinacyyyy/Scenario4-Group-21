// ===== v42（基于 v40，只改换方向）：耸肩一下 = 顺着转一格 上 -> 右 -> 下 -> 左 -> 上 ...
//   去掉“手背 + 耸肩”组合，其他（点击、移动、各种暂停、时间参数）和 v40 完全一样。
// ===== v40（基于 v39，只调快换方向）=====
//   v39 要等肩膀信号掉到很低（0.08）并持续 0.25 秒才认“松开”，所以每次换方向都要等很久。
//   v40：松开门槛 0.08 -> 0.15，持续 0.25 -> 0.12 秒；两次换方向间隔 0.6 -> 0.35 秒；耸肩后停移动 0.6 -> 0.35 秒。
//   如果又出现“耸一下被认成两下”，把 REL_MS 调回 200。
// ===== v39（基于 v38/v33）=====
//   耸肩单独一下 = 反向；【手背用着力的同时耸肩】= 换维度（不再靠“耸住多久”）
//   手心一开始用力（点击还没触发前）就暂停移动，点击后再停 0.4 秒，点的时候鼠标不会跑
//   耸肩后只停 0.6 秒移动（原来 1.2 秒）。换方向不再推鼠标。
//   用法：要换维度时，手背稍微用力（鼠标会动一点也没关系），保持住，同时耸一下肩，再一起放松。
// ===== v38（基于 v33）：耸住换维度更容易认出来 =====
//   耸住时信号会往下掉，以前掉到 SW_OFF 以下 0.15 秒就被当成“松开”，结果总是“反向”。
//   现在：SW_OFF 0.18 -> 0.08，松开要持续 0.25 秒，换维度只需耸住 0.45 秒。
// ===== v33：三块板（不用第四块，背部和耸肩分不开）=====
//   A0（CLICK_PIN）= 点击：手心用力并【保持约 0.1 秒】才算，抖一下不算；点完会被“用掉”，必须放松才能点下一次
//   A1 = 耸肩：短促一下 = 反向（上<->下 / 左<->右）；耸住 0.6 秒 = 换维度
//   A2 = 手背持续用力 = 移动
//   灯：L 灯亮 = 左右维度；RX 灯亮 = 往 下/右
//   想测是不是 A0 口坏了：把点击那根线插到 A5，再把下面 CLICK_PIN 改成 A5 上传
// v28：① 点击不再要求“最近 0.4 秒没移动”（手心用力会带起手背让鼠标动一下，以前就把点击挡掉了）；
//        被挡住的那一下也不再“吃掉”，挡住解除后还能点；点击时同时暂停移动 0.3 秒。
//      ② 点击门槛 CLICK_JUMP 0.45 -> 0.35，耸肩门槛 SW_ON 0.35 -> 0.28，换轴按住 0.8 -> 0.7 秒，移动时也能耸肩。
// ===== Demo 3（v27）：三块板做五个控制 —— 耸肩短/长区分“反向”和“换轴”，最多两下到任何方向 =====
// v27：耸肩【短促一下】= 反方向（上<->下 或 左<->右）；耸肩【按住约 0.8 秒】= 换轴（上下 <-> 左右）
//      两种动作都会把鼠标往新方向轻推一下作提示。移动最高速度调快（MAX_STEP 10）。
// 二头肌信号太弱、还总被手背盖过，所以这一版不用二头肌（A4 不用接）。
//   A0 = 点击 —— 手心屈肌，短促用力一下（v25 的“相对跳变”点击）
//   A1 = 换方向 —— 耸肩短促一下 = 反向；耸住约 0.8 秒 = 换轴（换完鼠标会往新方向轻推一下）
//   A2 = 移动 —— 手背伸肌持续用力：往当前方向走，越用力越快
// LED：亮 = 现在是左/右，灭 = 现在是上/下。串口会打印 "# dir = UP/RIGHT/DOWN/LEFT"。
// D2 接 GND = 允许控制鼠标；'c' = 校准；'p' = 开/关打印；'r' = 放松 2 秒重新归零
// 校准：LED 闪 3 下 -> 放松 3 秒 -> 通道 1（点击）快速用力 3 下 -> 通道 2（耸肩）快速 3 下 -> 通道 3（手背）稳住 5 秒
#include <Mouse.h>

const int NCH = 3;
#define CLICK_PIN A0
const int PINS[NCH] = {CLICK_PIN, A1, A2};
const char* NAMES[NCH] = {"click", "switch", "move"};
const bool PEAK_CAL[NCH] = {true, true, false};   // true = 按“快速 3 下”的峰值校准
const int PIN_EN = 2, PIN_CAL = 3, LED = 13, LED_RX = 17;

const float ON_N  = 0.30;              // 超过 = 用力
const float OFF_N = 0.15;              // 低于 = 放松
const float CLICK_JUMP = 0.50;    // 点击：比最近低点高出这么多就算一下（点不出来调小，乱点调大）
const float CLICK_REARM = 0.4;    // 回落到（峰值-低点）的这个比例以下才能点下一次
const float SW_ON = 0.28,    SW_OFF = 0.15;      // 切换：耸肩
const float MOVE_ON = 0.40;            // 手背移动门槛：嫌难启动就调小，乱跑就调大
const unsigned long LONG_MS = 450;     // 耸肩按住超过这么久 = 换轴；比这短 = 反向
const unsigned long REL_MS = 120;      // 低于 SW_OFF 这么久算松开
const int NUDGE = 0;                   // 换方向后往新方向推几像素作提示（不想要就改 0）
const unsigned long HOLD_MS = 300;     // 放松保持这么久才算这一下结束（点击、切换都用）
const unsigned long CLICK_CONFIRM = 60;
const unsigned long MIN_GAP = 400;
const unsigned long CLICK_HOLD = 100;  // 跳高要保持这么久才算点击（还乱点就调到 150）     // 两次点击最短间隔
const unsigned long SWITCH_CONFIRM = 60;
const unsigned long SWITCH_GAP = 350;  // 两次切换最短间隔
const unsigned long CROSS_LOCK = 400;  // 一个通道动作后，这么久内不认其他通道的点击 / 切换
const int MIN_STEP = 1, MAX_STEP = 10;  // 精细移动（太慢就把 MAX_STEP 调大）
const float MIN_RANGE = 0.06;
const unsigned long MOVE_LOCK_AFTER_SW = 350;
const float W_COMBO = 0.30;            // 手背超过这个就算“手背在用力”（换维度组合用）
const unsigned long COMBO_PRE = 250;   // 耸肩开始前这么久内手背用过力，也算组合
const unsigned long MOVE_LOCK_AFTER_CLICK = 400; // A1 放松后多久才允许移动（耸肩后手臂信号的尾巴大约 1 秒）

float e[NCH], base[NCH], mvc[NCH];
bool valid[NCH];
float holdAvg[NCH][NCH];   // 校准第 c 路时，各路的平均电压
float xt[NCH][NCH];        // xt[c][j]：第 c 路用力时，第 j 路被带起来多少（归一化）
bool calibrated = false, streaming = true;
int dir = 0;                           // 0 上，1 右，2 下，3 左
const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
const char* DIRN[4] = {"UP", "RIGHT", "DOWN", "LEFT"};

// 点击 / 切换共用的“短促一下”检测
struct Burst { bool on; bool done; unsigned long start, offAt, last; };
Burst bClick = {false, false, 0, 0, 0}, bSwitch = {false, false, 0, 0, 0};
bool swOn = false, swDone = false; unsigned long swStart = 0, swHigh = 0;
unsigned long clkAbove = 0; float cs = 0;
unsigned long lastWristHigh = 0, palmActiveAt = 0;
float clkLow = 9, clkPeak = 0; bool clkArmed = true;
unsigned long lastMove = 0, lastClickAct = 0, lastSwitchAct = 0, swActiveAt = 0;

float readV(int pin) { analogRead(pin); delayMicroseconds(200); return analogRead(pin) * 5.0 / 1023.0; }
void updateEnv() { for (int i = 0; i < NCH; i++) e[i] = 0.8 * e[i] + 0.2 * readV(PINS[i]); }
void blink(int n) { for (int i = 0; i < n; i++) { digitalWrite(LED, HIGH); delay(200); digitalWrite(LED, LOW); delay(200); } }
bool canPrint() { return Serial && Serial.availableForWrite() > 48; }

void calibrate() {
  blink(3);
  digitalWrite(LED, LOW); Serial.println("# relax ALL 3s");
  float sum[NCH] = {0}; long n = 0; unsigned long t0 = millis();
  while (millis() - t0 < 3000) { updateEnv(); for (int i = 0; i < NCH; i++) sum[i] += e[i]; n++; delay(10); }
  for (int i = 0; i < NCH; i++) base[i] = sum[i] / n;

  for (int c = 0; c < NCH; c++) {
    delay(500); blink(c + 1);
    digitalWrite(LED, HIGH);
    Serial.print("# channel "); Serial.print(c + 1); Serial.print(" ("); Serial.print(NAMES[c]);
    Serial.println(PEAK_CAL[c] ? "): 3 quick presses in 5s" : "): hold steady 5s");
    float peak = 0, s = e[c]; t0 = millis();
    float hs[NCH] = {0}; long hn = 0;
    while (millis() - t0 < 5000) {
      updateEnv();
      if (millis() - t0 > 1500) { for (int j = 0; j < NCH; j++) hs[j] += e[j]; hn++; }
      if (PEAK_CAL[c]) { if (e[c] > peak) peak = e[c]; }
      else { s = 0.95 * s + 0.05 * e[c]; if (millis() - t0 > 500 && s > peak) peak = s; }
      delay(10);
    }
    digitalWrite(LED, LOW);
    for (int j = 0; j < NCH; j++) holdAvg[c][j] = hn ? hs[j] / hn : base[j];
    mvc[c] = PEAK_CAL[c] ? base[c] + 0.7 * (peak - base[c]) : peak;
    valid[c] = (mvc[c] - base[c] >= MIN_RANGE);
  }
  blink(2);
  for (int i = 0; i < NCH; i++) {
    Serial.print("# "); Serial.print(NAMES[i]); Serial.print(" base="); Serial.print(base[i], 3);
    Serial.print(" mvc="); Serial.print(mvc[i], 3); Serial.println(valid[i] ? "" : "  -> OFF (range too small)");
    if (!valid[i]) mvc[i] = base[i] + MIN_RANGE;
  }
  for (int c = 0; c < NCH; c++) for (int j = 0; j < NCH; j++) {
    float v = (holdAvg[c][j] - base[j]) / (mvc[j] - base[j]);
    xt[c][j] = (c == j || !valid[c] || !valid[j]) ? 0 : (v < 0 ? 0 : (v > 0.9 ? 0.9 : v));
  }
  calibrated = true; clkArmed = true; clkLow = 9; streaming = false; dir = 0;
  bClick.on = bSwitch.on = false;
  Serial.println("# dir = UP. paused, type p to start printing data");
}

void rebase() {
  Serial.println("# relax ALL 2s (re-zero)");
  float range[NCH]; for (int i = 0; i < NCH; i++) range[i] = mvc[i] - base[i];
  float sum[NCH] = {0}; long n = 0; unsigned long t0 = millis();
  digitalWrite(LED, HIGH);
  while (millis() - t0 < 2000) { updateEnv(); for (int i = 0; i < NCH; i++) sum[i] += e[i]; n++; delay(10); }
  digitalWrite(LED, LOW);
  for (int i = 0; i < NCH; i++) { base[i] = sum[i] / n; mvc[i] = base[i] + range[i];
    Serial.print("# "); Serial.print(NAMES[i]); Serial.print(" base="); Serial.println(base[i], 3); }
  bClick.on = bSwitch.on = false; swOn = false; clkArmed = true; clkLow = 9;
}

float norm(int i) {
  if (!valid[i]) return 0;
  float v = (e[i] - base[i]) / (mvc[i] - base[i]);
  return v < 0 ? 0 : (v > 2 ? 2 : v);
}

void trackBase(int i, bool resting) {
  float range = mvc[i] - base[i];
  if (e[i] < base[i]) base[i] = 0.95 * base[i] + 0.05 * e[i];
  else if (resting) base[i] = 0.999 * base[i] + 0.001 * e[i];
  mvc[i] = base[i] + range;
}

// “短促一下”：超过 ON_N 并保持 confirmMs 就触发一次；之后要放松 HOLD_MS 才能再触发
// allowed = 现在允许触发（没在移动、没被其他通道锁住）；返回 true = 这次触发了
bool burst(Burst &b, float v, bool allowed, unsigned long now, unsigned long confirmMs, unsigned long gapMs, float onT, float offT) {
  bool fired = false;
  if (!b.on && v > onT && allowed) { b.on = true; b.start = now; b.offAt = now; b.done = false; }
  if (b.on) {
    if (!b.done && now - b.start > confirmMs) {
      if (v > onT && allowed && now - b.last > gapMs) { b.last = now; fired = true; }
      b.done = true;
    }
    if (v > offT) b.offAt = now;
    else if (now - b.offAt > HOLD_MS) b.on = false;
  }
  return fired;
}

void setup() {
  pinMode(PIN_EN, INPUT_PULLUP); pinMode(PIN_CAL, INPUT_PULLUP); pinMode(LED, OUTPUT); pinMode(LED_RX, OUTPUT); digitalWrite(LED_RX, HIGH);
  for (int i = 0; i < NCH; i++) { e[i] = 0; base[i] = 0; mvc[i] = 1; valid[i] = false; }
  Serial.begin(115200);
  Mouse.begin();
}

void loop() {
  if (Serial.available()) { char ch = Serial.read(); if (ch == 'c') calibrate(); if (ch == 'p') streaming = !streaming; if (ch == 'r' && calibrated) rebase(); }
  if (digitalRead(PIN_CAL) == LOW) { delay(300); calibrate(); }

  updateEnv();
  if (!calibrated) {
    digitalWrite(LED, (millis() / 500) % 2);
    if (canPrint()) {
      for (int i = 0; i < NCH; i++) { Serial.print(i ? ",A" : "A"); Serial.print(i); Serial.print(":"); Serial.print(e[i], 3); }
      Serial.println();
    }
    delay(10); return;
  }

  float n[NCH]; for (int i = 0; i < NCH; i++) n[i] = norm(i);
  unsigned long now = millis();
  bool en = digitalRead(PIN_EN) == LOW;

  // ---- A1 在用力（或刚用完力）时，暂停移动 ----
  if (n[1] > SW_OFF) swActiveAt = now;
  if (n[2] > W_COMBO) lastWristHigh = now;
  if (cs - clkLow > 0.2 && n[0] > n[2]) palmActiveAt = now;      // 手心开始用力（比手背大）
  bool moveBlocked = (valid[1] && (now - swActiveAt < MOVE_LOCK_AFTER_SW)) || (now - lastClickAct < MOVE_LOCK_AFTER_CLICK)
                     || (now - palmActiveAt < 400);

  // ---- 移动：手背持续用力 = 往当前方向走 ----
  float m1 = n[2];
  float v = 0;
  if (m1 > MOVE_ON) v = min(1.0f, (m1 - MOVE_ON) / (1.0f - MOVE_ON) + 0.01f);
  if (moveBlocked) v = 0;
  int step = 0;
  if (v > 0) step = MIN_STEP + v * (MAX_STEP - MIN_STEP);
  bool moving = step != 0;
  if (moving) {
    lastMove = now;
    if (en) Mouse.move(DX[dir] * step, DY[dir] * step);
  }

  bool quiet = !moving && now - lastMove > CROSS_LOCK;

  // ---- 换方向：A1 耸肩。短促一下 = 反向；按住 LONG_MS = 换轴 ----
  int switched = 0;
  bool swAllowed = now - lastClickAct > CROSS_LOCK && now - lastSwitchAct > SWITCH_GAP;
  if (!swOn && n[1] > SW_ON && swAllowed) { swOn = true; swDone = false; swStart = now; swHigh = now; }
  if (swOn) {
    if (n[1] > SW_OFF) swHigh = now;
    if (now - swHigh > REL_MS) {                          // 松开了：看这期间手背有没有用力
      if (swHigh - swStart > SWITCH_CONFIRM) {
        dir = (dir + 1) % 4; switched = 2;                  // v42：耸肩一下 = 顺着转一格
      }
      swOn = false;
    }
    if (switched) {
      lastSwitchAct = now;
      if (en && NUDGE) Mouse.move(DX[dir] * NUDGE, DY[dir] * NUDGE);
      if (canPrint()) { Serial.print("# dir = "); Serial.println(DIRN[dir]); }
    }
  }

  // ---- 点击：A0 比最近低点跳高 CLICK_JUMP，并保持 CLICK_HOLD 毫秒 ----
  int clicked = 0;
  cs = 0.7 * cs + 0.3 * n[0];             // 再平滑一次，压掉抖动
  float c0 = cs;
  bool clkAllowed = now - lastSwitchAct > CROSS_LOCK && !swOn;
  if (clkArmed) {
    if (c0 - clkLow > CLICK_JUMP) {
      if (clkAbove == 0) clkAbove = now;
      if (now - clkAbove >= CLICK_HOLD) {
        if (clkAllowed && now - lastClickAct > MIN_GAP) {
          if (en) Mouse.click(MOUSE_LEFT);
          lastClickAct = now; clicked = 1;
        }
        clkArmed = false; clkPeak = c0; clkAbove = 0;   // 不管点没点，这一下都用掉
      }
    } else {
      clkAbove = 0;
      if (c0 < clkLow) clkLow = c0; else clkLow += 0.002;
    }
  } else {
    if (c0 > clkPeak) clkPeak = c0;
    if (c0 < clkLow + CLICK_REARM * (clkPeak - clkLow)) { clkArmed = true; clkLow = c0; }
  }

  for (int i = 0; i < NCH; i++) trackBase(i, n[i] < OFF_N);
  digitalWrite(LED, dir % 2);
  digitalWrite(LED_RX, (dir == 1 || dir == 2) ? LOW : HIGH);

  if (!streaming || !canPrint()) { delay(10); return; }
  for (int i = 0; i < NCH; i++) { if (i) Serial.print(","); Serial.print(NAMES[i]); Serial.print(":"); Serial.print(n[i], 2); }
  Serial.print(",clkLow:"); Serial.print(clkLow, 2);
  Serial.print(",clk:"); Serial.print(clicked);
  Serial.print(",sw:"); Serial.print(switched);
  Serial.print(",dir:"); Serial.print(dir); Serial.print(",en:"); Serial.print(en ? 1 : 0);
  Serial.print(",mvblock:"); Serial.println(moveBlocked ? 1 : 0);
  delay(10);
}
