/*
  Demo 1 - EMG click (Arduino Leonardo, 1 channel)
  Step 3 + Step 4：肌肉收缩一次 = 鼠标点击一次

  Signal chain:
  analogRead(A0) -> smooth -> compare with thresholds (hysteresis)
                 -> rising edge = press, falling edge = release

  SAFETY ("Don't lock yourself out of Arduino"):
  - DRY_RUN = true  -> only prints "CLICK", the mouse is never touched.
  - DRY_RUN = false -> the mouse works ONLY while pin 2 is wired to GND.
                       Pull the wire out = mouse stops at once.
*/

#include <Mouse.h>

// ===================== 1. Settings you will change =====================
const bool  DRY_RUN     = true;   // true = Step 3 (print only), false = Step 4 (real mouse)
const bool  SHOW_PLOT   = false;  // true = numbers for Serial Plotter, false = text messages
const float ON_PERCENT  = 0.30;   // above rest + 30% of range -> "contracting"  用力
const float OFF_PERCENT = 0.15;   // below rest + 15% of range -> "relaxed"      放松

// ===================== 2. Pins and timing =====================
const int EMG_PIN    = A0;            // envelope from stage 5
const int ENABLE_PIN = 2;             // wire to GND = mouse allowed  总开关
const int LED_PIN    = LED_BUILTIN;   // on-board LED lights while contracting

const unsigned long SAMPLE_MS = 10;   // read every 10 ms (100 Hz)
const unsigned long CAL_MS    = 3000; // each calibration phase lasts 3 s
const float SMOOTH            = 0.3;  // 0..1, smaller = smoother but slower
const int   MIN_RANGE         = 30;   // (max - rest) must be at least this, else redo calibration

// ===================== 3. Variables that change while running =====================
int   restLevel = 0;      // average value when relaxed
int   maxLevel  = 0;      // peak value when squeezing hard
int   onTh      = 0;      // ON threshold
int   offTh     = 0;      // OFF threshold
float env       = 0;      // smoothed signal
bool  active       = false;  // are we in the "contracting" state now?
bool  mousePressed = false;  // is the left button currently held down?
unsigned long lastSample = 0;
unsigned long clickCount = 0;

// ---------------------------------------------------------------------
// Small helper functions
// ---------------------------------------------------------------------

// Read A0 and smooth it a little (exponential moving average)
float readSmoothed() {
  int raw = analogRead(EMG_PIN);
  env = env + SMOOTH * (raw - env);
  return env;
}

// The mouse may move only if NOT dry run AND pin 2 is connected to GND
bool mouseAllowed() {
  return (!DRY_RUN) && (digitalRead(ENABLE_PIN) == LOW);
}

// Let go of the mouse button if we are holding it
void safeRelease() {
  if (mousePressed) {
    Mouse.release(MOUSE_LEFT);
    mousePressed = false;
  }
}

// Called once when the contraction STARTS (rising edge)
void onContractionStart() {
  clickCount++;
  digitalWrite(LED_PIN, HIGH);
  if (mouseAllowed()) {
    Mouse.press(MOUSE_LEFT);
    mousePressed = true;
  }
  if (!SHOW_PLOT) {
    Serial.print("CLICK #");
    Serial.print(clickCount);
    if (DRY_RUN)              Serial.println("   (dry run, mouse not used)");
    else if (!mouseAllowed()) Serial.println("   (pin 2 not on GND, mouse disabled)");
    else                      Serial.println("   (mouse pressed)");
  }
}

// Called once when the contraction ENDS (falling edge)
void onContractionEnd() {
  digitalWrite(LED_PIN, LOW);
  safeRelease();
  if (!SHOW_PLOT) Serial.println("   release");
}

// Print "3... 2... 1... GO!"
void countdown(const char* message) {
  Serial.println(message);
  for (int i = 3; i >= 1; i--) {
    Serial.print("  ");
    Serial.print(i);
    Serial.println("...");
    delay(1000);
  }
  Serial.println("  GO!");
}

// Average of A0 over `ms` milliseconds (used for rest)
int measureAverage(unsigned long ms) {
  long sum = 0;
  long n = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    sum += analogRead(EMG_PIN);
    n++;
    delay(SAMPLE_MS);
  }
  return sum / n;
}

// Highest smoothed value over `ms` milliseconds (used for max contraction)
int measurePeak(unsigned long ms) {
  float e = analogRead(EMG_PIN);
  float peak = e;
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    e = e + SMOOTH * (analogRead(EMG_PIN) - e);
    if (e > peak) peak = e;
    delay(SAMPLE_MS);
  }
  return (int)peak;
}

// Wait until the user types something in the Serial Monitor
void waitForKey(const char* message) {
  while (Serial.available()) Serial.read();   // clear old input
  Serial.println(message);
  while (!Serial.available()) { }              // wait
  delay(50);
  while (Serial.available()) Serial.read();   // clear the key + Enter
}

// ---------------------------------------------------------------------
// Calibration: 3 s relax, 3 s maximum squeeze, then set thresholds
// ---------------------------------------------------------------------
void calibrate() {
  safeRelease();                 // never hold the mouse during calibration
  active = false;
  digitalWrite(LED_PIN, LOW);

  int range = 0;
  do {
    Serial.println();
    Serial.println("===== CALIBRATION =====");
    countdown("Phase A: RELAX completely for 3 s. Starting in");
    restLevel = measureAverage(CAL_MS);
    Serial.print("  rest = ");
    Serial.println(restLevel);

    countdown("Phase B: SQUEEZE as hard as you can for 3 s. Starting in");
    maxLevel = measurePeak(CAL_MS);
    Serial.print("  max  = ");
    Serial.println(maxLevel);

    range = maxLevel - restLevel;
    if (range < MIN_RANGE) {
      Serial.println("  !! Difference too small. Check electrodes, wires and the rectifier.");
      Serial.println("  !! Trying again in 3 s...");
      delay(3000);
    }
  } while (range < MIN_RANGE);

  onTh  = restLevel + (int)(ON_PERCENT  * range);
  offTh = restLevel + (int)(OFF_PERCENT * range);

  Serial.print("  ON threshold  = "); Serial.println(onTh);
  Serial.print("  OFF threshold = "); Serial.println(offTh);
  Serial.println("Calibration done. Type c + Enter any time to calibrate again.");
  Serial.println();

  env = restLevel;               // start the smoother from rest
  lastSample = millis();
}

// ---------------------------------------------------------------------
// setup(): runs once
// ---------------------------------------------------------------------
void setup() {
  pinMode(ENABLE_PIN, INPUT_PULLUP);   // not connected = HIGH = mouse OFF
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(115200);
  Mouse.begin();

  // Leonardo does not restart when the Serial Monitor opens,
  // so we wait for a key press to be sure you can see the prompts.
  while (!Serial) { }
  Serial.println("EMG click - Demo 1");
  Serial.println(DRY_RUN ? "Mode: DRY RUN (prints CLICK only)"
                         : "Mode: REAL MOUSE (only while pin 2 is on GND)");
  waitForKey("Type any letter and press Enter to start calibration.");

  calibrate();
}

// ---------------------------------------------------------------------
// loop(): runs again and again forever
// ---------------------------------------------------------------------
void loop() {
  // (a) Typed "c"? -> calibrate again (useful when the muscle gets tired)
  if (Serial.available()) {
    char ch = Serial.read();
    if (ch == 'c' || ch == 'C') calibrate();
  }

  // (b) Safety: wire removed from pin 2 -> let go of the mouse immediately
  if (digitalRead(ENABLE_PIN) == HIGH) safeRelease();

  // (c) Only continue every 10 ms
  if (millis() - lastSample < SAMPLE_MS) return;
  lastSample = millis();

  // (d) Read and smooth the envelope
  float e = readSmoothed();

  // (e) Hysteresis + edge detection
  if (!active && e > onTh) {           // relaxed -> contracting  (rising edge)
    active = true;
    onContractionStart();
  } else if (active && e < offTh) {    // contracting -> relaxed  (falling edge)
    active = false;
    onContractionEnd();
  }

  // (f) Optional: numbers for the Serial Plotter
  if (SHOW_PLOT) {
    Serial.print("env:");    Serial.print(e);
    Serial.print(",ON:");    Serial.print(onTh);
    Serial.print(",OFF:");   Serial.print(offTh);
    Serial.print(",state:"); Serial.println(active ? maxLevel : restLevel);
  }
}
