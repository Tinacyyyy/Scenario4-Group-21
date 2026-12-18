// ===== v42 (based on v40, only direction switching changed): one shrug = rotate one step clockwise UP -> RIGHT -> DOWN -> LEFT -> UP ...
//   Removed the "extensor + shrug" combo; everything else (click, move, all pauses, timing parameters) is identical to v40.
// ===== v40 (based on v39, only made direction switching faster) =====
//   v39 waited for the shoulder signal to drop very low (0.08) and stay there 0.25 s before counting it as "released", so every direction switch took a long time.
//   v40: release threshold 0.08 -> 0.15, release hold 0.25 -> 0.12 s; gap between switches 0.6 -> 0.35 s; movement pause after a shrug 0.6 -> 0.35 s.
//   If one shrug starts getting counted as two again, set REL_MS back to 200.
// ===== v39 (based on v38/v33) =====
//   Single shrug = reverse; [shrug while the extensor is engaged] = switch axis (no longer based on "how long the shrug is held")
//   Movement pauses as soon as the flexor starts contracting (before the click fires) and for 0.4 s after the click, so the cursor doesn't drift while clicking
//   Movement now pauses only 0.6 s after a shrug (was 1.2 s). Switching direction no longer nudges the cursor.
//   Usage: to switch axis, lightly engage the extensor (fine if the cursor moves a bit), hold it, shrug once, then relax both together.
// ===== v38 (based on v33): held-shrug axis switch is easier to detect =====
//   The signal sags during a held shrug; before, dropping below SW_OFF for 0.15 s counted as "released", so it always came out as "reverse".
//   Now: SW_OFF 0.18 -> 0.08, release must last 0.25 s, axis switch needs only a 0.45 s hold.
// ===== v33: three boards (no fourth one; back and shrug signals can't be separated) =====
//   A0 (CLICK_PIN) = click: flexor must contract and [hold ~0.1 s] to count, a twitch doesn't; each click is "used up", relax before the next one
//   A1 = shrug: quick one = reverse (UP<->DOWN / LEFT<->RIGHT); hold 0.6 s = switch axis
//   A2 = sustained extensor contraction = move
//   LEDs: L on = left/right axis; RX on = moving DOWN/RIGHT
//   To test whether the A0 pin is broken: move the click wire to A5, change CLICK_PIN below to A5, and re-upload
// v28: (1) Click no longer requires "no movement in the last 0.4 s" (flexor effort also lifts the extensor and moves the cursor a bit, which used to block the click);
//        a blocked press is no longer "consumed" and can still click once the block clears; movement also pauses 0.3 s on click.
//      (2) Click threshold CLICK_JUMP 0.45 -> 0.35, shrug threshold SW_ON 0.35 -> 0.28, axis-switch hold 0.8 -> 0.7 s; shrugging now also works while moving.
// ===== Demo 3 (v27): five controls from three boards -- short/long shrug distinguishes "reverse" vs "switch axis", any direction in at most two shrugs =====
// v27: [quick] shrug = reverse (UP<->DOWN or LEFT<->RIGHT); shrug [held ~0.8 s] = switch axis (vertical <-> horizontal)
//      Both actions nudge the cursor slightly toward the new direction as feedback. Max movement speed raised (MAX_STEP 10).
// Biceps signal is too weak and keeps getting swamped by the extensor, so this version doesn't use biceps (A4 not connected).
//   A0 = click -- palm flexor, one quick contraction (v25's "relative jump" click)
//   A1 = change direction -- quick shrug = reverse; hold ~0.8 s = switch axis (cursor nudges toward the new direction afterward)
//   A2 = move -- sustained back-of-hand extensor contraction: moves in the current direction, harder = faster
// LED: on = currently left/right, off = currently up/down. Serial prints "# dir = UP/RIGHT/DOWN/LEFT".
// D2 to GND = enable mouse control; 'c' = calibrate; 'p' = toggle printing; 'r' = relax 2 s to re-zero
// Calibration: LED blinks 3x -> relax 3 s -> channel 1 (click) 3 quick contractions -> channel 2 (shrug) 3 quick shrugs -> channel 3 (extensor) hold steady 5 s
#include <Mouse.h>

const int NCH = 3;
#define CLICK_PIN A0
const int PINS[NCH] = {CLICK_PIN, A1, A2};
const char* NAMES[NCH] = {"click", "switch", "move"};
const bool PEAK_CAL[NCH] = {true, true, false};   // true = press three times
const int PIN_EN = 2, PIN_CAL = 3, LED = 13, LED_RX = 17;

const float ON_N  = 0.30;              // above = contracting
const float OFF_N = 0.15;              // below = relaxed
const float CLICK_JUMP = 0.50;    // click: rising this far above the recent low = one click (lower if clicks don't register, raise if it clicks randomly)
const float CLICK_REARM = 0.4;    // must fall below this fraction of (peak - low) before the next click is allowed
const float SW_ON = 0.28,    SW_OFF = 0.15;      // switch: shrug
const float MOVE_ON = 0.40;            // extensor move threshold: lower if hard to start, raise if the cursor wanders
const unsigned long LONG_MS = 450;     // shrug held longer than this = switch axis; shorter = reverse
const unsigned long REL_MS = 120;      // below SW_OFF for this long = released
const int NUDGE = 0;                   // pixels to nudge toward the new direction after a switch, as feedback (0 = off)
const unsigned long HOLD_MS = 300;     // must stay relaxed this long for a press to count as finished (used by click and switch)
const unsigned long CLICK_CONFIRM = 60;
const unsigned long MIN_GAP = 400;
const unsigned long CLICK_HOLD = 100;  // rise must be held this long to count as a click (raise to 150 if it still clicks randomly)     // minimum gap between two clicks
const unsigned long SWITCH_CONFIRM = 60;
const unsigned long SWITCH_GAP = 350;  // minimum gap between two switches
const unsigned long CROSS_LOCK = 400;  // after one channel acts, ignore clicks / switches from the other channels for this long
const int MIN_STEP = 1, MAX_STEP = 10;  // fine movement (raise MAX_STEP if too slow)
const float MIN_RANGE = 0.06;
const unsigned long MOVE_LOCK_AFTER_SW = 350;
const float W_COMBO = 0.30;            // extensor above this counts as "extensor engaged" (for the axis-switch combo)
const unsigned long COMBO_PRE = 250;   // extensor engaged within this long before the shrug starts also counts as the combo
const unsigned long MOVE_LOCK_AFTER_CLICK = 400; // how long after A1 relaxes before movement is allowed (arm signal tail after a shrug is about 1 s)
float e[NCH], base[NCH], mvc[NCH];
bool valid[NCH];
float holdAvg[NCH][NCH];   // average voltage of each channel while calibrating channel c
float xt[NCH][NCH];        // xt[c][j]: how much channel j gets dragged up when channel c contracts (normalized)
bool calibrated = false, streaming = true;
int dir = 0;                           // 0 up, 1 right, 2 down, 3 left
const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
const char* DIRN[4] = {"UP", "RIGHT", "DOWN", "LEFT"};

// "Quick burst" detection shared by click / switch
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

// "Quick burst": fires once after staying above ON_N for confirmMs; must then relax for HOLD_MS before it can fire again
// allowed = firing is permitted right now (not moving, not locked by another channel); returns true = fired this time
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

    // ---- Pause movement while A1 is active (or just finished) ----
  if (n[1] > SW_OFF) swActiveAt = now;
  if (n[2] > W_COMBO) lastWristHigh = now;
  if (cs - clkLow > 0.2 && n[0] > n[2]) palmActiveAt = now;      // flexor starting to contract (stronger than extensor)
  bool moveBlocked = (valid[1] && (now - swActiveAt < MOVE_LOCK_AFTER_SW)) || (now - lastClickAct < MOVE_LOCK_AFTER_CLICK)
                     || (now - palmActiveAt < 400);

    // ---- Move: sustained extensor contraction = move in the current direction ----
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

    // ---- Change direction: A1 shrug. Quick = reverse; hold LONG_MS = switch axis ----
  int switched = 0;
  bool swAllowed = now - lastClickAct > CROSS_LOCK && now - lastSwitchAct > SWITCH_GAP;
  if (!swOn && n[1] > SW_ON && swAllowed) { swOn = true; swDone = false; swStart = now; swHigh = now; }
  if (swOn) {
    if (n[1] > SW_OFF) swHigh = now;
      if (now - swHigh > REL_MS) {                          // released: check whether the extensor was engaged during the shrug
      if (swHigh - swStart > SWITCH_CONFIRM) {
        dir = (dir + 1) % 4; switched = 2;                  // v42：one shrug = rotate one step clockwise
      }
      swOn = false;
    }
    if (switched) {
      lastSwitchAct = now;
      if (en && NUDGE) Mouse.move(DX[dir] * NUDGE, DY[dir] * NUDGE);
      if (canPrint()) { Serial.print("# dir = "); Serial.println(DIRN[dir]); }
    }
  }

    // ---- Click: A0 jumps CLICK_JUMP above the recent low and holds for CLICK_HOLD ms ----
  int clicked = 0;
  cs = 0.7 * cs + 0.3 * n[0];             // extra smoothing pass to suppress jitter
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
            clkArmed = false; clkPeak = c0; clkAbove = 0;   // consume this press whether or not it clicked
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
