/*
  Step 2 - Look at the EMG envelope on A0 (Serial Plotter)
  Step 2：only importing the values from A0 towards the Ardurino

  How to use:
  1. Upload this sketch to the Leonardo.
  2. Tools -> Serial Plotter, set baud rate to 115200.
  3. Relax for a few seconds, then squeeze. Write down:
       rest value
       squeeze value 
*/

const int EMG_PIN = A0;          // envelope from stage 5 goes here

void setup() {
  Serial.begin(115200);
}

void loop() {
  int raw = analogRead(EMG_PIN); // 0..1023  (0 V .. 5 V)

  // "low" and "high" are fixed lines so the plot does not keep rescaling
  Serial.print("low:0,high:1023,A0:");
  Serial.println(raw);

  delay(10);                     // read every 10 ms = 100 times per second
}
